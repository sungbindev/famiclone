/*
 * ------------------------------------------------------------------------
 * 名称：bitmap-text.cpp
 * 说明：位图文字显示电路的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/mapper-chips/bitmap-text/bitmap-text.hpp"

namespace ember::logic::hardware::mapper_chips {

namespace {

/** 图案表与名称表的分界：$2000 以下是图案表。 */
constexpr std::uint16_t PATTERN_END = 0x2000;
/** 名称表页内属性表的起点：偏移 $3C0 及以上是属性字节。 */
constexpr std::uint16_t ATTRIBUTE_OFFSET = 0x3C0;
constexpr std::uint16_t PAGE_MASK = 0x3FF;
/** 一个图块背景要读的图案字节数：低位平面与高位平面。 */
constexpr std::uint8_t PATTERNS_PER_TILE = 2;
/** 图案地址的位 12（图案表选择）与位 3（图块内低位平面与高位平面的分界）。 */
constexpr std::uint16_t TABLE_BIT = 0x1000;
constexpr std::uint16_t PLANE_BIT = 0x0008;
/** 名称表地址的位 9（第 16 行起为屏幕下半）与位 0（列的奇偶）。 */
constexpr std::uint16_t LOWER_HALF_BIT = 0x0200;
constexpr std::uint16_t ODD_COLUMN_BIT = 0x0001;

}  // namespace

void BitmapText::reset() {
  textMode_ = false;
  tileAddress_ = 0;
  pendingPatterns_ = 0;
  backgroundFetch_ = false;
}

void BitmapText::writeRegister(std::uint16_t address, std::uint8_t value) {
  static_cast<void>(address);
  textMode_ = value != 0;
}

void BitmapText::onVideoAddress(std::uint16_t address) {
  if (address < PATTERN_END) {
    backgroundFetch_ = pendingPatterns_ > 0;
    if (pendingPatterns_ > 0) --pendingPatterns_;
    return;
  }
  backgroundFetch_ = false;
  if ((address & PAGE_MASK) >= ATTRIBUTE_OFFSET) {
    pendingPatterns_ = PATTERNS_PER_TILE;
  } else {
    tileAddress_ = address;
    pendingPatterns_ = 0;
  }
}

std::uint16_t BitmapText::remapVideoRead(std::uint16_t address) {
  if (!textMode_ || !backgroundFetch_ || address >= PATTERN_END) return address;
  std::uint16_t remapped = static_cast<std::uint16_t>(address & ~(TABLE_BIT | PLANE_BIT));
  if ((tileAddress_ & LOWER_HALF_BIT) != 0) remapped = static_cast<std::uint16_t>(remapped | TABLE_BIT);
  if ((tileAddress_ & ODD_COLUMN_BIT) != 0) remapped = static_cast<std::uint16_t>(remapped | PLANE_BIT);
  return remapped;
}

std::size_t BitmapText::bankSize(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return 0;
}

unsigned BitmapText::bank(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return 0;
}

std::vector<contracts::hardware::CircuitStateField> BitmapText::state() const { return {{"textMode", textMode_ ? 1U : 0U, "位图模式是否打开"}}; }

}  // namespace ember::logic::hardware::mapper_chips
