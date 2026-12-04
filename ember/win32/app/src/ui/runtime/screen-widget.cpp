/*
 * ------------------------------------------------------------------------
 * 名称：screen-widget.cpp
 * 说明：运行画面控件的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：无。
 * ------------------------------------------------------------------------
 */

#include "ui/runtime/screen-widget.hpp"

#include <algorithm>
#include <cmath>

#include "rujian/ui/canvas.hpp"
#include "rujian/ui/offscreen.hpp"
#include "rujian/ui/root.hpp"

namespace ember::win32::ui {

namespace {

/** 提示框里的提示显示几秒后消失，不一直遮挡画面。 */
constexpr unsigned kHintMilliseconds = 4000;

OverlayState overlayStateOf(contracts::MachineState state) {
  switch (state) {
    case contracts::MachineState::None: return OverlayState::NotPoweredOn;
    case contracts::MachineState::Off: return OverlayState::PoweredOff;
    case contracts::MachineState::Paused: return OverlayState::Paused;
    case contracts::MachineState::Unknown:
    case contracts::MachineState::Running: break;
  }
  return OverlayState::Hidden;
}

}  // namespace

ScreenWidget::ScreenWidget(contracts::RuntimeModel& model, contracts::ScreenHost& host, contracts::ScreenInput& input) : model_(model), host_(host), input_(input), view_(model.view()), resetCountSeen_(view_.resetCount) {
  unsubscribe_ = model_.subscribe([this] { refresh(); });
  model_.setScreenFocus([this] { focusScreen(); });
  host_.setOnMouseReleased([this] {
    /* 外壳自己放开了鼠标（双击右键等）：同样告诉核心。 */
    if (mouseCaptured_) input_.mouseLeave(0);
    mouseCaptured_ = false;
    buttons_ = 0;
  });
  host_.setOnMachineCursorLost([this] {
    if (mouseCaptured_) releaseMouse();
  });
  applyView();
  host_.setFrameVisible(false);
}

ScreenWidget::~ScreenWidget() {
  if (unsubscribe_) unsubscribe_();
  model_.setScreenFocus({});
  host_.setOnMouseReleased({});
  host_.setOnMachineCursorLost({});
  if (hintTimer_ != 0 && host() != nullptr) host()->stopTimer(hintTimer_);
  host_.setKeyboardMode(contracts::KeyboardMode::Off);
  host_.setMouseCaptured(false);
  host_.setOverlay(nullptr, 0, 0, {}, 0);
  host_.setBounds(shared::ScreenRect{});
}

void ScreenWidget::setWindowActive(bool active) {
  if (windowActive_ == active) return;
  windowActive_ = active;
  updateKeyboard();
}

void ScreenWidget::focusScreen() {
  if (host() != nullptr) host()->setFocus(this, false);
}

void ScreenWidget::setFullScreen(bool fullScreen) {
  if (fullScreen_ == fullScreen) return;
  fullScreen_ = fullScreen;
  applyView();
  updateBox();
}

bool ScreenWidget::stretching() const { return fullScreen_ && view_.screen.fullScreenStretch; }

void ScreenWidget::setEdgeBorder(double width) {
  if (edgeBorder_ == width) return;
  edgeBorder_ = width;
  updateBox();
}

double ScreenWidget::edgeInset(double border, double scale) {
  if (border <= 0 || scale <= 0) return 0;
  return std::max(1.0, std::ceil(border * scale - 1e-6)) / scale;
}

void ScreenWidget::applyView() { host_.setView(view_.screen.aspect, stretching() ? shared::ScreenScaling::Stretch : view_.screen.scaling, view_.screen.filter, view_.screen.color, view_.screen.showAllLines); }

void ScreenWidget::arrange(const rujian::ui::Rect& bounds) {
  Widget::arrange(bounds);
  updateBox();
}

void ScreenWidget::paint(rujian::ui::Canvas& canvas) {
  // 画面子窗口盖在这里；它还没有显示（或被弹层挖开）的地方是黑底
  if (box_.width > 0 && box_.height > 0) canvas.fillRect(box_, rujian::ui::Color::rgba(0, 0, 0));
}

void ScreenWidget::updateBox() {
  if (host() == nullptr) return;
  rujian::ui::Rect area = bounds();
  const double scale = host()->scale();
  // 窗口边框画在最外圈、盖在画面子窗口上面，画面框左右要避开它
  if (!fullScreen_ && edgeBorder_ > 0) {
    const double border = edgeInset(edgeBorder_, scale);
    const double left = std::max(area.x, border);
    const double right = std::min(area.right(), host()->viewportSize().width - border);
    area = rujian::ui::Rect{left, area.y, std::max(0.0, right - left), area.height};
  }
  const double ratio = host_.nominalRatio();
  // 拉伸铺满时画面框就是整个显示区，不再按比例留边
  const double width = stretching() ? area.width : std::min(area.width, area.height * ratio);
  const double height = stretching() ? area.height : (ratio > 0 ? width / ratio : 0);
  box_ = rujian::ui::Rect{area.x + (area.width - width) / 2, area.y + (area.height - height) / 2, std::max(0.0, width), std::max(0.0, height)};
  // 子窗口的位置与大小取整到设备像素：左上角四舍五入，右下角也四舍五入，相邻内容之间不留缝
  const int left = static_cast<int>(std::lround(box_.x * scale));
  const int top = static_cast<int>(std::lround(box_.y * scale));
  const int right = static_cast<int>(std::lround(box_.right() * scale));
  const int bottom = static_cast<int>(std::lround(box_.bottom() * scale));
  deviceRect_ = (right > left && bottom > top) ? shared::ScreenRect{left, top, right - left, bottom - top} : shared::ScreenRect{};
  host_.setBounds(deviceRect_);
  updateOverlay();
  invalidate();
}

void ScreenWidget::refresh() {
  const contracts::RuntimeView previous = view_;
  view_ = model_.view();
  applyView();
  host_.setFrameVisible(view_.state == contracts::MachineState::Paused || view_.state == contracts::MachineState::Running);
  // 不再带鼠标（或关掉了“点击画面捕获鼠标”）时，已有的捕获立即释放
  if (!view_.capturesMouse && mouseCaptured_) releaseMouse();
  updateHints();
  updateKeyboard();
  if (previous.screen.aspect != view_.screen.aspect || previous.screen.showAllLines != view_.screen.showAllLines || previous.screen.fullScreenStretch != view_.screen.fullScreenStretch) updateBox();
  else updateOverlay();
}

void ScreenWidget::updateHints() {
  const bool active = view_.state == contracts::MachineState::Running || view_.state == contracts::MachineState::Paused;
  const bool mouse = view_.capturesMouse && active;
  const bool keyboard = view_.exclusiveKeyboard && active;
  bool restart = false;
  const bool reset = view_.resetCount != resetCountSeen_;
  resetCountSeen_ = view_.resetCount;
  if (mouse != mouseHintEligible_ || (reset && mouse)) {
    mouseHintEligible_ = mouse;
    mouseHintShown_ = mouse;
    restart = restart || mouse;
  }
  if (keyboard != keyboardHintEligible_ || (reset && keyboard)) {
    keyboardHintEligible_ = keyboard;
    keyboardHintShown_ = keyboard;
    restart = restart || keyboard;
  }
  // 还有提示在计时且没有新的提示出现时，保持原来的计时
  if (!restart && (mouseHintShown_ || keyboardHintShown_)) return;
  if (hintTimer_ != 0 && host() != nullptr) host()->stopTimer(hintTimer_);
  hintTimer_ = 0;
  if (restart && host() != nullptr) hintTimer_ = host()->startTimer(this, kHintMilliseconds);
}

void ScreenWidget::onTimer(unsigned id) {
  if (id != hintTimer_) return;
  hintTimer_ = 0;
  mouseHintShown_ = false;
  keyboardHintShown_ = false;
  updateOverlay();
}

void ScreenWidget::updateOverlay() {
  if (host() == nullptr) return;
  OverlayKey key;
  key.state = overlayStateOf(view_.state);
  key.mouseHint = mouseHintShown_;
  key.keyboardHint = keyboardHintShown_;
  key.padHints = view_.padHints;
  key.width = deviceRect_.width;
  key.height = deviceRect_.height;
  key.scale = host()->scale();
  if (overlayDrawn_ && key == overlayKey_) return;
  overlayKey_ = key;
  overlayDrawn_ = true;
  if ((key.state == OverlayState::Hidden && !key.mouseHint && !key.keyboardHint && key.padHints.empty()) || key.width <= 0 || key.height <= 0) {
    host_.setOverlay(nullptr, 0, 0, {}, 0);
    return;
  }
  const double scale = key.scale;
  const rujian::ui::Size logical{key.width / scale, key.height / scale};
  rujian::ui::Root root(rujian::ui::ThemeName::Dark, scale);
  auto view = std::make_unique<ScreenOverlayView>(key.state, key.mouseHint, key.keyboardHint, key.padHints);
  const ScreenOverlayView* viewPointer = view.get();
  root.setContent(std::move(view));
  root.layout(logical);
  rujian::ui::OffscreenSurface surface(logical, scale);
  if (!surface.render(root, rujian::ui::Color::rgba(0, 0, 0, 0))) {
    host_.setOverlay(nullptr, 0, 0, {}, 0);
    return;
  }
  // 提示框的设备像素矩形与画的时候一样，边缘四舍五入到设备像素
  std::vector<shared::ScreenRect> glass;
  for (const auto& box : viewPointer->glassRects()) {
    const int left = static_cast<int>(std::lround(box.x * scale));
    const int top = static_cast<int>(std::lround(box.y * scale));
    const int right = static_cast<int>(std::lround(box.right() * scale));
    const int bottom = static_cast<int>(std::lround(box.bottom() * scale));
    if (right > left && bottom > top) glass.push_back(shared::ScreenRect{left, top, right - left, bottom - top});
  }
  const auto pixels = surface.pixels();
  host_.setOverlay(pixels.data(), surface.pixelWidth(), surface.pixelHeight(), glass, static_cast<int>(std::lround(ScreenOverlayView::kCornerRadius * scale)));
}

void ScreenWidget::updateKeyboard() {
  // 持有焦点且窗口在前台时才采集键盘；学习机与 Family BASIC 键盘独占（独占期间应用里所有窗口都收不到键盘消息），经典 FC 共享，快捷键照常生效
  const bool want = focused() && windowActive_;
  const contracts::KeyboardMode mode = !want ? contracts::KeyboardMode::Off : (view_.exclusiveKeyboard ? contracts::KeyboardMode::Exclusive : contracts::KeyboardMode::Shared);
  if (mode != keyboardMode_) {
    keyboardMode_ = mode;
    host_.setKeyboardMode(mode);
  }
  if (!want && mouseCaptured_) releaseMouse();
}

void ScreenWidget::onStateChanged() {
  Widget::onStateChanged();
  updateKeyboard();
  // 指针离开画面：按最后的位置上报一次 leave（按着键拖动时等松开之后）
  if (!hovered() && inside_ && buttons_ == 0 && !mouseCaptured_) {
    inside_ = false;
    if (!view_.capturesMouse) input_.mouseLeave(0);
  }
}

void ScreenWidget::releaseMouse() {
  host_.setMouseCaptured(false);
  /* 告诉核心鼠标已经放开：插在手柄插座上的鼠标让出插座，手柄恢复工作。 */
  if (mouseCaptured_) input_.mouseLeave(0);
  mouseCaptured_ = false;
  buttons_ = 0;
}

rujian::ui::Point ScreenWidget::toDevice(rujian::ui::Point position) const {
  const double scale = host() != nullptr ? host()->scale() : 1.0;
  return rujian::ui::Point{position.x * scale - deviceRect_.x, position.y * scale - deviceRect_.y};
}

int ScreenWidget::buttonBit(rujian::ui::MouseButton button) {
  switch (button) {
    case rujian::ui::MouseButton::Left: return contracts::kMouseButtonLeft;
    case rujian::ui::MouseButton::Right: return contracts::kMouseButtonRight;
    case rujian::ui::MouseButton::Middle: return contracts::kMouseButtonMiddle;
    case rujian::ui::MouseButton::None: break;
  }
  return 0;
}

bool ScreenWidget::onMouseDown(const rujian::ui::MouseEvent& event) {
  if (mouseCaptured_) return true;
  focusScreen();
  if (view_.capturesMouse) {
    // 第一次点击只用来捕获，不把这次按下送给机器
    mouseCaptured_ = host_.setMouseCaptured(true);
    /* 送一次没有位移的移动，告诉核心鼠标已经接通（插在手柄插座上的鼠标从这时起占用插座）。 */
    if (mouseCaptured_) input_.mouseMoveBy(contracts::MouseKind::Move, 0, 0, 0, 0);
    return true;
  }
  const int bit = buttonBit(event.button);
  buttons_ |= bit;
  // 按住拖到画面之外再松开，松开事件也要到这里
  if (host() != nullptr) host()->captureMouse(this);
  const rujian::ui::Point device = toDevice(event.position);
  if (const auto point = host_.toFramePoint(device.x, device.y)) input_.mouseAt(contracts::MouseKind::Down, *point, buttons_, 0);
  return true;
}

bool ScreenWidget::onMouseUp(const rujian::ui::MouseEvent& event) {
  if (mouseCaptured_ || view_.capturesMouse) return true;
  buttons_ &= ~buttonBit(event.button);
  const rujian::ui::Point device = toDevice(event.position);
  if (const auto point = host_.toFramePoint(device.x, device.y)) input_.mouseAt(contracts::MouseKind::Up, *point, buttons_, 0);
  if (buttons_ == 0 && host() != nullptr) host()->releaseMouse(this);
  return true;
}

bool ScreenWidget::onMouseMove(const rujian::ui::MouseEvent& event) {
  inside_ = true;
  // 开启了鼠标捕获的机器，没捕获时鼠标不进画面，里面的鼠标不跟着动
  if (mouseCaptured_ || view_.capturesMouse) return true;
  const rujian::ui::Point device = toDevice(event.position);
  if (const auto point = host_.toFramePoint(device.x, device.y)) input_.mouseAt(contracts::MouseKind::Move, *point, buttons_, 0);
  return true;
}

bool ScreenWidget::onMouseWheel(const rujian::ui::MouseEvent& event) {
  if (mouseCaptured_ || view_.capturesMouse) return true;
  const rujian::ui::Point device = toDevice(event.position);
  // 输入端口里向下滚是正，控件库里向上滚是正
  if (const auto point = host_.toFramePoint(device.x, device.y)) input_.mouseAt(contracts::MouseKind::Wheel, *point, buttons_, -event.wheelDelta);
  return true;
}

}  // namespace ember::win32::ui
