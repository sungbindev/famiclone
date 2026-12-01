/*
 * ------------------------------------------------------------------------
 * 名称：screen-widget-test.cpp
 * 说明：运行画面控件的机器鼠标测试：指针在画面框里时隐藏 Windows 指针并把移动量、按键与滚轮交给机器，移出画面框、窗口失去前台或关掉设置时让出。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-02
 * 备注：用控件库的根容器当宿主，鼠标事件经根容器的输入入口送入，路径与窗口收到系统消息后一致；画面宿主与输入端口用记录调用的假实现。
 *       布局：窗口 400x200，画面框是居中的 200x200（窗口坐标 x 从 100 到 300），两侧是黑边；画面框里 1 个设备像素对应标准帧的 1.28 个单位（横）与 1.2 个单位（纵）。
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

/** 画面框是正方形：宽高比 1。 */
class FakeScreenHost final : public contracts::ScreenHost {
 public:
  void setBounds(const shared::ScreenRect& rect) override { rect_ = rect; }
  void setView(shared::ScreenAspect, shared::ScreenScaling, shared::ScreenFilter, bool) override {}
  [[nodiscard]] double nominalRatio() const override { return 1.0; }
  void setFrameVisible(bool) override {}
  void setOverlay(const std::uint8_t*, int, int, const std::vector<shared::ScreenRect>&, int) override {}
  [[nodiscard]] std::optional<shared::FramePoint> toFramePoint(double x, double y) const override {
    if (rect_.width <= 0 || rect_.height <= 0) return std::nullopt;
    return shared::FramePoint{x * shared::kNominalFrameWidth / rect_.width, y * shared::kNominalFrameHeight / rect_.height};
  }
  void setKeyboardMode(contracts::KeyboardMode) override {}

 private:
  shared::ScreenRect rect_;
};

/** 记录机器鼠标收到的事件。 */
class FakeScreenInput final : public contracts::ScreenInput {
 public:
  struct Event {
    contracts::MouseKind kind;
    double dx;
    double dy;
    int buttons;
    double wheel;
  };

  void nativeKey(const std::string&, bool) override {}
  void releaseAllKeys() override {}
  void mouseAt(contracts::MouseKind kind, const shared::FramePoint&, int buttons, double wheel) override { events.push_back({kind, 0, 0, buttons, wheel}); }
  void mouseMoveBy(contracts::MouseKind kind, double dx, double dy, int buttons, double wheel) override { events.push_back({kind, dx, dy, buttons, wheel}); }
  void mouseLeave(int buttons) override { events.push_back({contracts::MouseKind::Leave, 0, 0, buttons, 0}); }
  void pollGamepads(const std::vector<contracts::GamepadSample>&) override {}
  void disconnectGamepads() override {}

  std::vector<Event> events;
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

  Fixture() {
    model.current.state = contracts::MachineState::Running;
    model.current.capturesMouse = true;
    auto content = std::make_unique<ui::ScreenWidget>(model, host, input);
    widget = content.get();
    root.setContent(std::move(content));
    root.layout(rujian::ui::Size{400, 200});
  }

  /** 画面框里的一点：窗口坐标 (150, 100) 在标准帧上是 (64, 120)。 */
  void moveInside(double x = 150, double y = 100) { root.mouseMove(Point{x, y}, 0); }
};

TEST(ScreenWidgetMouse, InsideTheFrameThePointerIsHiddenAndMovesAreSentAsOffsets) {
  Fixture f;
  f.moveInside();
  EXPECT_TRUE(f.widget->usingMachineMouse());
  EXPECT_EQ(f.root.cursor(), rujian::ui::CursorKind::None);
  EXPECT_TRUE(f.input.events.empty()) << "进入后的第一次移动只记位置，不给位移";
  f.moveInside(170, 120);
  ASSERT_EQ(f.input.events.size(), 1U);
  EXPECT_EQ(f.input.events[0].kind, contracts::MouseKind::Move);
  EXPECT_NEAR(f.input.events[0].dx, 25.6, 0.01);
  EXPECT_NEAR(f.input.events[0].dy, 24.0, 0.01);
}

TEST(ScreenWidgetMouse, LeavingTheFrameShowsThePointerAndReportsOneLeave) {
  Fixture f;
  f.moveInside();
  f.root.mouseMove(Point{50, 100}, 0);
  EXPECT_FALSE(f.widget->usingMachineMouse());
  EXPECT_EQ(f.root.cursor(), rujian::ui::CursorKind::Arrow);
  ASSERT_EQ(f.input.events.size(), 1U);
  EXPECT_EQ(f.input.events[0].kind, contracts::MouseKind::Leave);
  f.root.mouseMove(Point{60, 100}, 0);
  EXPECT_EQ(f.input.events.size(), 1U) << "黑边上的移动不送给机器";
}

TEST(ScreenWidgetMouse, EnteringAgainDoesNotJumpTheMachinePointer) {
  Fixture f;
  f.moveInside();
  f.root.mouseMove(Point{50, 100}, 0);
  f.input.events.clear();
  f.moveInside(250, 150);
  EXPECT_TRUE(f.input.events.empty());
  f.moveInside(260, 150);
  ASSERT_EQ(f.input.events.size(), 1U);
  EXPECT_NEAR(f.input.events[0].dx, 12.8, 0.01);
  EXPECT_NEAR(f.input.events[0].dy, 0.0, 0.01);
}

TEST(ScreenWidgetMouse, ClicksAndWheelReachTheMachineOnlyInsideTheFrame) {
  Fixture f;
  f.root.mouseDown(Point{50, 100}, MouseButton::Left, 0);
  f.root.mouseUp(Point{50, 100}, MouseButton::Left, 0);
  EXPECT_TRUE(f.input.events.empty()) << "点在黑边上只把焦点给画面";
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  f.root.mouseUp(Point{150, 100}, MouseButton::Left, 0);
  ASSERT_EQ(f.input.events.size(), 2U);
  EXPECT_EQ(f.input.events[0].kind, contracts::MouseKind::Down);
  EXPECT_EQ(f.input.events[0].buttons, contracts::kMouseButtonLeft);
  EXPECT_EQ(f.input.events[1].kind, contracts::MouseKind::Up);
  EXPECT_EQ(f.input.events[1].buttons, 0);
  f.input.events.clear();
  f.root.mouseWheel(Point{150, 100}, 1, 0);
  ASSERT_EQ(f.input.events.size(), 1U);
  EXPECT_EQ(f.input.events[0].kind, contracts::MouseKind::Wheel);
  EXPECT_DOUBLE_EQ(f.input.events[0].wheel, -1) << "向上滚是负";
}

TEST(ScreenWidgetMouse, DraggingOutWithAButtonHeldReportsTheLeaveAfterTheRelease) {
  Fixture f;
  f.root.mouseDown(Point{150, 100}, MouseButton::Left, 0);
  f.root.mouseMove(Point{50, 100}, 0);
  ASSERT_EQ(f.input.events.size(), 1U) << "按着键拖出去时只有按下";
  f.root.mouseUp(Point{50, 100}, MouseButton::Left, 0);
  ASSERT_EQ(f.input.events.size(), 3U);
  EXPECT_EQ(f.input.events[1].kind, contracts::MouseKind::Up);
  EXPECT_EQ(f.input.events[2].kind, contracts::MouseKind::Leave);
}

TEST(ScreenWidgetMouse, TheWindowLosingTheForegroundOrTheSettingGoingOffGivesTheMouseBack) {
  Fixture f;
  f.moveInside();
  f.widget->setWindowActive(false);
  EXPECT_FALSE(f.widget->usingMachineMouse());
  EXPECT_EQ(f.root.cursor(), rujian::ui::CursorKind::Arrow);
  ASSERT_EQ(f.input.events.size(), 1U);
  EXPECT_EQ(f.input.events[0].kind, contracts::MouseKind::Leave);
  f.moveInside(160, 100);
  EXPECT_FALSE(f.widget->usingMachineMouse()) << "不在前台时指针在画面框里也不使用机器鼠标";

  f.widget->setWindowActive(true);
  f.moveInside();
  EXPECT_TRUE(f.widget->usingMachineMouse());
  f.model.current.capturesMouse = false;
  f.model.notify();
  EXPECT_FALSE(f.widget->usingMachineMouse());
  EXPECT_EQ(f.root.cursor(), rujian::ui::CursorKind::Arrow);
}

}  // namespace
}  // namespace ember::win32
