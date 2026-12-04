/*
 * ------------------------------------------------------------------------
 * 名称：mouse-bung.cpp
 * 说明：邦谷鼠标的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-01
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/mouse-bung/mouse-bung.hpp"

namespace ember::logic::hardware {

namespace {

/** 一次取走的位移的范围（一个有符号字节）。 */
constexpr int TAKE_MIN = -128;
constexpr int TAKE_MAX = 127;

}  // namespace

void MouseBung::reset() {
  motion_.clear();
  buttons_ = 0;
}

void MouseBung::move(int dx, int dy, std::uint8_t buttons) {
  motion_.add(dx, dy);
  buttons_ = buttons;
}

MouseBung::Report MouseBung::take() {
  const shared::Motion taken = motion_.take(TAKE_MIN, TAKE_MAX);
  return Report{static_cast<std::int8_t>(taken.dx), static_cast<std::int8_t>(taken.dy), buttons_};
}

}  // namespace ember::logic::hardware
