/*
 * ------------------------------------------------------------------------
 * 名称：screen-overlay-test.cpp
 * 说明：画面右下角提示框的排版测试：键盘独占的提示框贴着右下角，没有提示时没有框。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-20
 * 备注：用控件库的离屏根容器排版。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <memory>
#include <vector>

#include "rujian/ui/root.hpp"
#include "ui/runtime/screen-overlay-view.hpp"

namespace ember::win32 {
namespace {

std::vector<rujian::ui::Rect> boxesOf(bool keyboard) {
  rujian::ui::Root root(rujian::ui::ThemeName::Dark, 1.0);
  auto view = std::make_unique<ui::ScreenOverlayView>(ui::OverlayState::Hidden, keyboard);
  const ui::ScreenOverlayView* pointer = view.get();
  root.setContent(std::move(view));
  root.layout(rujian::ui::Size{600, 400});
  return pointer->glassRects();
}

TEST(ScreenOverlayView, TheKeyboardHintHasABoxAtTheBottomRightInsideTheScreen) {
  const auto boxes = boxesOf(true);
  ASSERT_EQ(boxes.size(), 1U);
  EXPECT_LE(boxes[0].bottom(), 400.0);
  EXPECT_LE(boxes[0].right(), 600.0);
  EXPECT_GT(boxes[0].x, 0.0);
  EXPECT_GT(boxes[0].y, 200.0);
}

TEST(ScreenOverlayView, WithoutTheHintThereIsNoBox) { EXPECT_TRUE(boxesOf(false).empty()); }

}  // namespace
}  // namespace ember::win32
