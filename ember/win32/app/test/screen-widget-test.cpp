/*
 * ------------------------------------------------------------------------
 * 名称：screen-widget-test.cpp
 * 说明：运行画面控件的鼠标测试：带鼠标的机器点击画面才捕获，没捕获时鼠标不进机器，
 *       确认机器没有光标、双击右键或关掉设置时释放；不带鼠标的机器照常直接交给机器；
 *       画面框占满窗口宽度时左右避开窗口边框。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-02
 * 备注：用控件库的根容器当宿主，鼠标事件经根容器的输入入口送入，路径与窗口收到系统消息后一致；
 *       画面宿主与输入端口用记录调用的假实现。
 *       布局：窗口 400x200，画面框是居中的 200x200（窗口坐标 x 从 100 到 300），两侧是黑边。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <vector>

#include "contracts/input/screen-input.hpp"
#include "contracts/runtime/runtime-model.hpp"
#include "contracts/runtime/screen-host.hpp"
#include "rujian/ui/root.hpp"
#include "ui/runtime/screen-widget.hpp"

namespace ember::win32 {
namespace {

using rujian::ui::MouseButton;
using rujian::ui::Point;

/** 画面框是正方形：宽高比 1；记录是否被捕获，并能模拟用户释放与机器光标丢失。 */
class FakeScreenHost final : public contracts::ScreenHost {
 public:
  void setBounds(const shared::ScreenRect& rect) override { rect_ = rect; }
  void setView(shared::ScreenAspect, shared::ScreenScaling, shared::ScreenFilter, shared::ScreenColor color, bool) override { color_ = color; }
  [[nodiscard]] double nominalRatio() const override { return 1.0; }
  void setFrameVisible(bool) override {}
  void setOverlay(const std::uint8_t*, int, int, const std::vector<shared::ScreenRect>&, int) override {}
  [[nodiscard]] std::optional<shared::FramePoint> toFramePoint(double x, double y) const override {
    if (rect_.width <= 0 || rect_.height <= 0) return std::nullopt;
    return shared::FramePoint{x * shared::kNominalFrameWidth / rect_.width, y * shared::kNominalFrameHeight / rect_.height};
  }
  void setKeyboardMode(contracts::KeyboardMode) override {}
  bool setMouseCaptured(bool captured) override {
    captured_ = captured;
    return captured_;
  }
  void setOnMouseReleased(std::function<void()> handler) override { onReleased_ = std::move(handler); }
  void setOnMachineCursorLost(std::function<void()> handler) override { onCursorLost_ = std::move(handler); }

  /** 模拟用户双击右键释放。 */
  void releaseByUser() {
    captured_ = false;
    if (onReleased_) onReleased_();
  }
  /** 模拟核心确认机器没有光标。 */
  void loseCursor() {
    if (onCursorLost_) onCursorLost_();
  }
  [[nodiscard]] bool captured() const { return captured_; }
  /** 最近一次收到的画面色彩。 */
  [[nodiscard]] shared::ScreenColor color() const { return color_; }

 private:
  shared::ScreenRect rect_;
  shared::ScreenColor color_{shared::kDefaultScreenColor};
  bool captured_{false};
  std::function<void()> onReleased_;
  std::function<void()> onCursorLost_;
};

/** 记录机器鼠标收到的事件。 */
class FakeScreenInput final : public contracts::ScreenInput {
 public:
  void nativeKey(const std::string&, bool) override {}
  void releaseAllKeys() override {}
  void mouseAt(contracts::MouseKind kind, const shared::FramePoint&, int, double) override { kinds.push_back(kind); }
  void mouseMoveBy(contracts::MouseKind kind, double, double, int, double) override { kinds.push_back(kind); }
  void mouseLeave(int) override { kinds.push_back(contracts::MouseKind::Leave); }
  void pollGamepads(const std::vector<contracts::GamepadSample>&) override {}
  void disconnectGamepads() override {}

  [[nodiscard]] int count(contracts::MouseKind kind) const {
    int total = 0;
    for (const auto item : kinds) total += item == kind ? 1 : 0;
    return total;
  }

  std::vector<contracts::MouseKind> kinds;
};

class FakeRuntimeModel final : public contracts::RuntimeModel {
 public:
  [[nodiscard]] contracts::RuntimeView view() const override { return current; }
  void togglePower() override {}
  void togglePause() override {}
  void softReset() override {}
  void hardReset() override {}
  void setVolume(int) override {}
  void toggleMute() override {}
  void setScreenFocus(std::function<void()>) override {}
  [[nodiscard]] std::function<void()> subscribe(std::function<void()> handler) override {
    handler_ = std::move(handler);
    return [this] { handler_ = {}; };
  }

  /** 改了 current 之后调用，让画面控件重新读取。 */
  void notify() {
    if (handler_) handler_();
  }

  contracts::RuntimeView current;

 private:
  std::function<void()> handler_;
};

struct Fixture {
  FakeRuntimeModel model;
  FakeScreenHost host;
  FakeScreenInput input;
  rujian::ui::Root root{rujian::ui::ThemeName::Dark, 1.0};
  ui::ScreenWidget* widget{nullptr};

  explicit Fixture(bool capturesMouse) {
    model.current.state = contracts::MachineState::Running;
    model.current.capturesMouse = capturesMouse;
    auto content = std::make_unique<ui::ScreenWidget>(model, host, input);
    widget = content.get();
    root.setContent(std::move(content));
    root.layout(rujian::ui::Size{400, 200});
  }

  /** 画面框里的一点（窗口坐标 150,100）。 */
  void moveInside(double x = 150, double y = 100) { root.mouseMove(Point{x, y}, 0); }
};

TEST(ScreenWidgetLayout, TheScreenBoxStaysInsideTheWindowBorder) {
  Fixture f(false);
  f.widget->setEdgeBorder(1.0);
  f.root.layout(rujian::ui::Size{200, 200});  // 画面框宽度占满窗口
  const shared::ScreenRect& rect = f.widget->deviceRect();
  EXPECT_EQ(rect.x, 1) << "左边留出 1 像素的边框";
  EXPECT_EQ(rect.width, 198) << "右边也留出 1 像素";
}

TEST(ScreenWidgetMouse, ClickingTheScreenCapturesTheMouseWithoutSendingTheClick) {
  Fixture f(true);
  f.moveInside();
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  EXPECT_TRUE(f.host.captured());
  EXPECT_EQ(f.input.count(contracts::MouseKind::Down), 0) << "第一次点击只用来捕获，不送给机器";
  EXPECT_EQ(f.input.count(contracts::MouseKind::Move), 1) << "捕获时送一次没有位移的移动，核心据此知道鼠标接通了";
}

TEST(ScreenWidgetMouse, ReleasingTheCaptureTellsTheCoreTheMouseLeft) {
  Fixture f(true);
  f.moveInside();
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  f.host.releaseByUser();
  EXPECT_EQ(f.input.count(contracts::MouseKind::Leave), 1) << "双击右键释放";
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  f.model.current.capturesMouse = false;
  f.model.notify();
  EXPECT_EQ(f.input.count(contracts::MouseKind::Leave), 2) << "机器不再带鼠标时释放";
}

TEST(ScreenWidgetMouse, WithoutClickingNothingGoesToTheMachine) {
  Fixture f(true);
  f.moveInside(10, 100);
  f.moveInside(150, 100);
  f.moveInside(170, 110);
  f.root.mouseWheel(Point{150, 100}, 1, 0);
  f.moveInside(350, 100);
  EXPECT_FALSE(f.host.captured());
  EXPECT_TRUE(f.input.kinds.empty()) << "没点击画面时，移动、滚轮与离开都不送给机器";
}

TEST(ScreenWidgetMouse, ConfirmingThatTheMachineHasNoCursorReleasesTheCapture) {
  Fixture f(true);
  f.moveInside();
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  ASSERT_TRUE(f.host.captured());
  f.host.loseCursor();
  EXPECT_FALSE(f.host.captured());
}

TEST(ScreenWidgetMouse, CursorLostWhileNotCapturedDoesNothing) {
  Fixture f(true);
  f.host.loseCursor();
  EXPECT_FALSE(f.host.captured());
  EXPECT_TRUE(f.input.kinds.empty());
}

TEST(ScreenWidgetMouse, DoubleRightClickReleaseAllowsCapturingAgain) {
  Fixture f(true);
  f.moveInside();
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  ASSERT_TRUE(f.host.captured());
  f.host.releaseByUser();
  EXPECT_FALSE(f.host.captured());
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  EXPECT_TRUE(f.host.captured());
}

TEST(ScreenWidgetMouse, TurningOffTheSettingReleasesTheCapture) {
  Fixture f(true);
  f.moveInside();
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  ASSERT_TRUE(f.host.captured());
  f.model.current.capturesMouse = false;
  f.model.notify();
  EXPECT_FALSE(f.host.captured());
}

TEST(ScreenWidgetView, TheScreenColorGoesToTheHostAndFollowsTheModel) {
  Fixture f(false);
  EXPECT_EQ(f.host.color(), shared::ScreenColor::Color);
  f.model.current.screen.color = shared::ScreenColor::Green;
  f.model.notify();
  EXPECT_EQ(f.host.color(), shared::ScreenColor::Green);
}

TEST(ScreenWidgetMouse, MachinesWithoutAMouseGetTheClicksDirectly) {
  Fixture f(false);
  f.moveInside();
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  EXPECT_FALSE(f.host.captured());
  ASSERT_EQ(f.input.count(contracts::MouseKind::Down), 1);
  f.root.mouseUp(Point{150, 100}, MouseButton::Left, 0);
  EXPECT_EQ(f.input.count(contracts::MouseKind::Up), 1);
}

}  // namespace
}  // namespace ember::win32
