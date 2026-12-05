/*
 * ------------------------------------------------------------------------
 * 名称：progress-bar-test.cpp
 * 说明：进度条的测试：默认与自设的宽度、控件高 16、进度限制在 0 到 1、不可聚焦、布局后尺寸正确。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-05
 * 备注：进度条放在 (10,10)，没有网页基线，颜色与滑块的轨道一致。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <memory>

#include "rujian/ui/progress-bar.hpp"
#include "rujian/ui/root.hpp"

using namespace rujian::ui;

namespace {

class Holder final : public Widget {
 public:
  void arrange(const Rect& bounds) override {
    Widget::arrange(bounds);
    for (const auto& child : children()) {
      const Size size = child->measure({});
      child->arrange(Rect{10, 10, size.width, size.height});
    }
  }
};

}  // namespace

TEST(ProgressBar, MeasureIsTheDefaultWidthAndTheHitHeightUnlessWidthIsSet) {
  ProgressBar bar;
  Size size = bar.measure({});
  EXPECT_DOUBLE_EQ(size.width, 48);
  EXPECT_DOUBLE_EQ(size.height, 16);
  bar.setPreferredWidth(140);
  EXPECT_DOUBLE_EQ(bar.measure({}).width, 140);
}

TEST(ProgressBar, ValueIsLimitedToZeroAndOne) {
  ProgressBar bar;
  EXPECT_DOUBLE_EQ(bar.value(), 0);
  bar.setValue(0.37);
  EXPECT_DOUBLE_EQ(bar.value(), 0.37);
  bar.setValue(1.5);
  EXPECT_DOUBLE_EQ(bar.value(), 1);
  bar.setValue(-2);
  EXPECT_DOUBLE_EQ(bar.value(), 0);
}

TEST(ProgressBar, DoesNotTakeFocusAndSitsAtItsMeasuredSize) {
  Root root{ThemeName::Dark, 1.0};
  auto holder = std::make_unique<Holder>();
  auto created = std::make_unique<ProgressBar>();
  ProgressBar* bar = created.get();
  holder->addChild(std::move(created));
  root.setContent(std::move(holder));
  root.layout(Size{200, 60});
  bar->setValue(0.5);
  EXPECT_FALSE(bar->focusable());
  EXPECT_DOUBLE_EQ(bar->bounds().x, 10);
  EXPECT_DOUBLE_EQ(bar->bounds().width, 48);
  EXPECT_DOUBLE_EQ(bar->bounds().height, 16);
}
