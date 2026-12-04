/*
 * ------------------------------------------------------------------------
 * 名称：mouse-subor24.cpp
 * 说明：小霸王学习卡的 24 位串口鼠标的实现，见 mouse-subor24.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/mouse-subor24/mouse-subor24.hpp"

#include <algorithm>
#include <cstdlib>

namespace ember::logic::hardware {

namespace {

/** 包里各部分的位置。 */
constexpr std::uint32_t BIT_RIGHT = 0x010000;
constexpr std::uint32_t BIT_LEFT = 0x020000;
constexpr std::uint32_t BIT_DOWN = 0x040000;
constexpr std::uint32_t BIT_UP = 0x080000;
constexpr std::uint32_t BIT_FAST = 0x200000;
constexpr unsigned X_SHIFT = 8;
constexpr unsigned BUTTON_SHIFT = 22;
constexpr std::uint32_t COUNT_BITS = 0xFFFF;
/** 一个包里一个方向最多放的位移。 */
constexpr int MAX_COUNT = 127;

/** 界面的位移减半（保留最低位），使一像素的移动仍然算一次移动。 */
int halve(int value) { return (value >> 1) | (value & 1); }

}  // namespace

/** 回到刚上电的样子：没有包、没有累积、没有按键。 */
void MouseSubor24::reset() {
  packet_ = 0;
  bitPosition_ = PACKET_BITS;
  accumulatedX_ = 0;
  accumulatedY_ = 0;
  buttons_ = 0;
}

/** 位移累积到下一个包才送出，按键取最近一次的状态。 */
void MouseSubor24::move(int dx, int dy, std::uint8_t buttons) {
  accumulatedX_ += halve(dx);
  accumulatedY_ += halve(dy);
  buttons_ = buttons;
}

/** 低三位为 1 时把累积的位移取一部分放进包里，放进去的部分从累积里扣掉。 */
void MouseSubor24::write(std::uint8_t value) {
  if ((value & 0x07U) != 0x01U) return;
  const int amountX = std::min(std::abs(accumulatedX_), MAX_COUNT);
  const int amountY = std::min(std::abs(accumulatedY_), MAX_COUNT);
  std::uint32_t packet = 0;
  if (accumulatedY_ < 0) {
    packet |= BIT_UP | static_cast<std::uint32_t>(amountY);
    accumulatedY_ += amountY;
  } else if (accumulatedY_ > 0) {
    packet |= BIT_DOWN | static_cast<std::uint32_t>(amountY);
    accumulatedY_ -= amountY;
  }
  if (accumulatedX_ < 0) {
    packet |= BIT_LEFT | (static_cast<std::uint32_t>(amountX) << X_SHIFT);
    accumulatedX_ += amountX;
  } else if (accumulatedX_ > 0) {
    packet |= BIT_RIGHT | (static_cast<std::uint32_t>(amountX) << X_SHIFT);
    accumulatedX_ -= amountX;
  }
  if (amountX > 1 || amountY > 1) packet |= BIT_FAST;
  const std::uint32_t buttons = ((buttons_ & BUTTON_LEFT) != 0 ? 0x02U : 0U) | ((buttons_ & BUTTON_RIGHT) != 0 ? 0x01U : 0U);
  packet |= buttons << BUTTON_SHIFT;
  if (invertCounts_) packet ^= COUNT_BITS;
  packet_ = packet;
  bitPosition_ = 0;
}

/** 高位在先，读完 24 位之后不再有位。 */
bool MouseSubor24::read() {
  if (bitPosition_ >= PACKET_BITS) return false;
  const bool bit = ((packet_ >> (PACKET_BITS - 1 - bitPosition_)) & 1U) != 0;
  ++bitPosition_;
  return bit;
}

}  // namespace ember::logic::hardware
