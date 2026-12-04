/*
 * ------------------------------------------------------------------------
 * 名称：flyout.cpp
 * 说明：弹出面板的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：位置的算法与菜单弹层的 placeAbove 相同：
 *       上方放得下或上方更宽裕时放在上方，右边与锚点对齐并收进弹层可用范围。
 * ------------------------------------------------------------------------
 */

#include "rujian/ui/flyout.hpp"

#include <algorithm>
#include <vector>

#include "base/theme-tokens.hpp"

namespace rujian::ui {

namespace {

constexpr int kVirtualKeyTab = 0x09;
constexpr int kVirtualKeyEscape = 0x1B;

constexpr double kBorderWidth = 1.0;
constexpr double kPopupGap = 2.0;
constexpr double kViewportMargin = 8.0;

/** 按控件树的先后顺序收集可以用 Tab 切换到的控件。 */
void collectTabStops(Widget* widget, std::vector<Widget*>& out) {
  if (!widget->visible()) return;
  if (widget->enabled() && widget->focusable() && widget->tabStop()) out.push_back(widget);
  for (const auto& child : widget->children()) collectTabStops(child.get(), out);
}

}  // namespace

Flyout::Flyout() = default;

Flyout::~Flyout() {
  // 没有通知地关掉：调用方可能正在销毁
  if (open_ && host() != nullptr) host()->hideLayer(this);
}

void Flyout::setContent(std::unique_ptr<Widget> content) {
  if (content_ != nullptr) removeChild(content_);
  content_ = content != nullptr ? addChild(std::move(content)) : nullptr;
  if (open_) reposition();
}

void Flyout::setContentWidth(double width) {
  contentWidth_ = std::max(0.0, width);
  if (open_) reposition();
}

double Flyout::border() const { return host() != nullptr ? snapBorderWidth(kBorderWidth, host()->scale()) : kBorderWidth; }

Size Flyout::measure(Size /*available*/) {
  const double inset = tokens::space_page + border();
  const double contentHeight = content_ != nullptr ? content_->measure(Size{contentWidth_, 0}).height : 0;
  return Size{contentWidth_ + 2 * inset, contentHeight + 2 * inset};
}

void Flyout::arrange(const Rect& bounds) {
  setBounds(bounds);
  if (content_ == nullptr) return;
  const double inset = tokens::space_page + border();
  content_->arrange(bounds.inset(Insets::all(inset)));
}

void Flyout::place() {
  const Rect viewport = host()->layerViewport();
  const Size size = measure(Size{});
  const double below = viewport.bottom() - anchor_.bottom() - kViewportMargin;
  const double above = anchor_.y - viewport.y - kViewportMargin;
  const bool placeAbove = above >= size.height || above >= below;
  const double left = std::max(viewport.x + kViewportMargin, std::min(anchor_.right() - size.width, viewport.right() - kViewportMargin - size.width));
  arrange(Rect{left, placeAbove ? anchor_.y - kPopupGap - size.height : anchor_.bottom() + kPopupGap, size.width, size.height});
  invalidate();
}

void Flyout::open(Widget& owner, const Rect& anchor) {
  Host* shared = owner.host();
  if (open_ || shared == nullptr) return;
  owner_ = &owner;
  anchor_ = anchor;
  shared->showLayer(this, [this](Widget* hit) {
    // 在 owner 里按下（窗口大小变化时 hit 为空）：只有窗口大小变化才关闭
    for (Widget* widget = hit; widget != nullptr; widget = widget->parent()) {
      if (widget == owner_) return;
    }
    dismiss();
  }, true);
  open_ = true;
  place();
  Widget* focused = shared->focusedWidget();
  previous_ = focused == this ? nullptr : focused;
  shared->setFocus(this, false);
}

void Flyout::reposition() {
  if (open_ && host() != nullptr) place();
}

void Flyout::close() {
  if (!open_) return;
  open_ = false;
  Host* shared = host();
  if (shared == nullptr) return;
  // 焦点还在面板里时才还给原来的控件；已经被别处抢走就不动
  bool focusInside = false;
  for (Widget* widget = shared->focusedWidget(); widget != nullptr; widget = widget->parent()) {
    if (widget == this) focusInside = true;
  }
  Widget* target = previous_;
  previous_ = nullptr;
  if (focusInside) shared->setFocus(target, target != nullptr);
  shared->hideLayer(this);
}

void Flyout::dismiss() {
  close();
  if (onClosed_) onClosed_();
}

void Flyout::moveFocus(bool backward) {
  std::vector<Widget*> stops;
  if (content_ != nullptr) collectTabStops(content_, stops);
  if (stops.empty() || host() == nullptr) return;
  const auto current = std::find(stops.begin(), stops.end(), host()->focusedWidget());
  std::size_t index = 0;
  if (current == stops.end()) {
    index = backward ? stops.size() - 1 : 0;
  } else {
    const auto position = static_cast<std::size_t>(current - stops.begin());
    index = backward ? (position + stops.size() - 1) % stops.size() : (position + 1) % stops.size();
  }
  host()->setFocus(stops[index], true);
}

void Flyout::paint(Canvas& canvas) {
  const auto& colors = themeTokens(host()->theme());
  canvas.drawShadow(bounds(), tokens::menu_popup_radius, colors.menu_shadow);
  canvas.drawBox(bounds(), BoxStyle{.fill = colors.layer_background, .radius = tokens::menu_popup_radius, .borderWidth = kBorderWidth, .borderColor = colors.menu_border});
}

bool Flyout::onKeyDown(const KeyEvent& event) {
  if (event.virtualKey == kVirtualKeyEscape) {
    dismiss();
    return true;
  }
  if (event.virtualKey == kVirtualKeyTab && (event.modifiers & (kModifierCtrl | kModifierAlt)) == 0) {
    moveFocus((event.modifiers & kModifierShift) != 0);
    return true;
  }
  return false;
}

}  // namespace rujian::ui
