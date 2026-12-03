/*
 * ------------------------------------------------------------------------
 * 名称：nametable-quarter.cpp
 * 说明：按名称表分四带读图案的显示电路的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/mapper-chips/nametable-quarter/nametable-quarter.hpp"

namespace ember::logic::hardware::mapper_chips {

namespace {

/** 图案表与名称表的分界：$2000 以下是图案表。 */
constexpr std::uint16_t PATTERN_END = 0x2000;
/** 名称表页内属性表的起点：偏移 $3C0 及以上是属性字节。 */
constexpr std::uint16_t ATTRIBUTE_OFFSET = 0x3C0;
constexpr std::uint16_t PAGE_MASK = 0x3FF;
/** 一个图块背景要读的图案字节数：低位平面与高位平面。 */
constexpr std::uint8_t PATTERNS_PER_TILE = 2;
/** 带号取名称表地址的位 9-8。 */
constexpr unsigned QUARTER_SHIFT = 8;
constexpr std::uint16_t QUARTER_MASK = 0x03;
/** 图案地址的位 12（选图案表）、其余 12 位（4K 单元内的偏移），后半区在图案 RAM 里从 16K 起。 */
constexpr std::uint16_t TABLE_BIT = 0x1000;
constexpr std::uint16_t UNIT_MASK = 0x0FFF;
constexpr std::size_t UNIT_SIZE = 0x1000;
constexpr std::size_t HALF_SIZE = 0x4000;

}  // namespace

void NametableQuarter::reset() {
  bitmapMode_ = false;
  quarter_ = 0;
  pendingPatterns_ = 0;
  backgroundFetch_ = false;
}

void NametableQuarter::writeRegister(std::uint16_t address, std::uint8_t value) {
  static_cast<void>(address);
  bitmapMode_ = value != 0;
}

void NametableQuarter::onVideoAddress(std::uint16_t address) {
  if (address < PATTERN_END) {
    backgroundFetch_ = pendingPatterns_ > 0;
    if (pendingPatterns_ > 0) --pendingPatterns_;
    return;
  }
  backgroundFetch_ = false;
  if ((address & PAGE_MASK) >= ATTRIBUTE_OFFSET) {
    pendingPatterns_ = PATTERNS_PER_TILE;
  } else {
    quarter_ = static_cast<std::uint8_t>((address >> QUARTER_SHIFT) & QUARTER_MASK);
    pendingPatterns_ = 0;
  }
}

std::optional<std::uint8_t> NametableQuarter::readVideo(std::uint16_t address, const contracts::hardware::VideoSource& source) {
  if (!bitmapMode_ || !backgroundFetch_ || address >= PATTERN_END) return std::nullopt;
  const std::size_t half = (address & TABLE_BIT) != 0 ? HALF_SIZE : 0;
  return source.characterRam(half + quarter_ * UNIT_SIZE + (address & UNIT_MASK));
}

std::size_t NametableQuarter::bankSize(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return 0;
}

unsigned NametableQuarter::bank(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return 0;
}

std::vector<contracts::hardware::CircuitStateField> NametableQuarter::state() const { return {{"bitmap", bitmapMode_ ? 1U : 0U, "位图模式是否打开"}, {"quarter", quarter_, "当前带号（0 到 3）"}}; }

}  // namespace ember::logic::hardware::mapper_chips
