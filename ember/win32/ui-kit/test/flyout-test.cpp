/*
 * ------------------------------------------------------------------------
 * 名称：flyout-test.cpp
 * 说明：弹出面板的测试：在锚点上方打开、右边与锚点对齐并取得焦点，上方放不下时放到下方，
 *       面板里的控件能被点击，Tab 在面板里的控件之间循环，
 *       Esc 与点击面板之外关闭而点击打开它的控件不关闭，
 *       窗口大小变化时关闭，关闭后焦点还给打开前的控件。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：窗口 800×300，锚点（打开面板的控件）在 (600, 260)，宽 40、高 24；面板里放两个按钮。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <memory>

#include "rujian/ui/button.hpp"
#include "rujian/ui/flyout.hpp"
#include "rujian/ui/layout.hpp"
#include "rujian/ui/root.hpp"

using namespace rujian::ui;

namespace {

constexpr int kVkTab = 0x09;
constexpr int kVkEscape = 0x1B;

/** 打开面板的控件，能获得焦点（代表打开前有焦点的控件）。 */
class Anchor final : public Widget {
 public:
  [[nodiscard]] bool focusable() const override { return true; }
};

class Holder final : public Widget {
 public:
  explicit Holder(double anchorTop) : anchorTop_(anchorTop) {}
  void arrange(const Rect& bounds) override {
    Widget::arrange(bounds);
    for (const auto& child : children()) child->arrange(Rect{600, anchorTop_, 40, 24});
  }

 private:
  double anchorTop_;
};

struct Scene {
  Root root{ThemeName::Dark, 1.0};
  Anchor* anchor{nullptr};
  Flyout flyout;
  Button* first{nullptr};
  Button* second{nullptr};
  int clicks{0};
  int closed{0};

  explicit Scene(double anchorTop = 260) {
    auto holder = std::make_unique<Holder>(anchorTop);
    auto created = std::make_unique<Anchor>();
    anchor = created.get();
    holder->addChild(std::move(created));
    root.setContent(std::move(holder));
    root.layout(Size{800, 300});
    auto stack = std::make_unique<Stack>();
    auto button = std::make_unique<Button>("第一个");
    button->setOnClick([this] { ++clicks; });
    first = static_cast<Button*>(stack->addChild(std::move(button)));
    second = static_cast<Button*>(stack->addChild(std::make_unique<Button>("第二个")));
    flyout.setContentWidth(200);
    flyout.setContent(std::move(stack));
    flyout.setOnClosed([this] { ++closed; });
    root.setFocus(anchor, false);
  }

  void open() { flyout.open(*anchor, anchor->bounds()); }

  void click(Point point) {
    root.mouseMove(point, 0);
    root.mouseDown(point, MouseButton::Left, 0);
    root.mouseUp(point, MouseButton::Left, 0);
  }

  [[nodiscard]] static Point centerOf(const Widget& widget) { return Point{widget.bounds().x + widget.bounds().width / 2, widget.bounds().y + widget.bounds().height / 2}; }
};

}  // namespace

TEST(Flyout, OpensAboveTheAnchorAlignedToItsRightEdgeAndTakesTheFocus) {
  Scene s;
  s.open();
  ASSERT_TRUE(s.flyout.isOpen());
  EXPECT_LE(s.flyout.bounds().bottom(), s.anchor->bounds().y);
  EXPECT_DOUBLE_EQ(s.flyout.bounds().right(), s.anchor->bounds().right());
  EXPECT_GT(s.flyout.bounds().width, 200.0) << "内容宽度加上内边距与边框";
  EXPECT_TRUE(s.flyout.focused());
}

TEST(Flyout, FlipsBelowTheAnchorWhenThereIsNoRoomAbove) {
  Scene s(10);
  s.open();
  EXPECT_GE(s.flyout.bounds().y, s.anchor->bounds().bottom());
}

TEST(Flyout, ControlsInsideTheFlyoutCanBeClicked) {
  Scene s;
  s.open();
  s.click(Scene::centerOf(*s.first));
  EXPECT_EQ(s.clicks, 1);
  EXPECT_TRUE(s.flyout.isOpen()) << "点击面板里的控件不关闭面板";
}

TEST(Flyout, TabCyclesThroughTheControlsInsideTheFlyout) {
  Scene s;
  s.open();
  s.root.keyDown(kVkTab, 0, false);
  EXPECT_TRUE(s.first->focused());
  s.root.keyDown(kVkTab, 0, false);
  EXPECT_TRUE(s.second->focused());
  s.root.keyDown(kVkTab, 0, false);
  EXPECT_TRUE(s.first->focused()) << "到最后一个后回到第一个";
  s.root.keyDown(kVkTab, kModifierShift, false);
  EXPECT_TRUE(s.second->focused());
}

TEST(Flyout, EscapeClosesAndGivesTheFocusBack) {
  Scene s;
  s.open();
  s.root.keyDown(kVkTab, 0, false);
  s.root.keyDown(kVkEscape, 0, false);
  EXPECT_FALSE(s.flyout.isOpen());
  EXPECT_EQ(s.closed, 1);
  EXPECT_TRUE(s.anchor->focused()) << "焦点还给打开前的控件";
}

TEST(Flyout, PressingOutsideClosesButPressingTheOwnerDoesNot) {
  Scene s;
  s.open();
  s.click(Scene::centerOf(*s.anchor));
  EXPECT_TRUE(s.flyout.isOpen()) << "由打开它的控件自己决定";
  s.click(Point{20, 20});
  EXPECT_FALSE(s.flyout.isOpen());
  EXPECT_EQ(s.closed, 1);
}

TEST(Flyout, ResizingTheWindowCloses) {
  Scene s;
  s.open();
  s.root.layout(Size{700, 300});
  EXPECT_FALSE(s.flyout.isOpen());
}

TEST(Flyout, CloseDoesNotReportAndCanBeReopened) {
  Scene s;
  s.open();
  s.flyout.close();
  EXPECT_FALSE(s.flyout.isOpen());
  EXPECT_EQ(s.closed, 0);
  s.open();
  EXPECT_TRUE(s.flyout.isOpen());
}
