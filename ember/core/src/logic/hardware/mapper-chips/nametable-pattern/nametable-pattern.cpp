/*
 * ------------------------------------------------------------------------
 * 名称：nametable-pattern.cpp
 * 说明：“背景图案表跟随名称表”电路的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/mapper-chips/nametable-pattern/nametable-pattern.hpp"

namespace ember::logic::hardware::mapper_chips {

namespace {

/** 图案表与名称表的分界：$2000 以下是图案表。 */
constexpr std::uint16_t PATTERN_END = 0x2000;
/** 名称表页内属性表的起点：偏移 $3C0 及以上是属性字节。 */
constexpr std::uint16_t ATTRIBUTE_OFFSET = 0x3C0;
constexpr std::uint16_t PAGE_MASK = 0x3FF;
/** 名称表地址里选名称表的位 11-10。 */
constexpr unsigned NAMETABLE_SHIFT = 10;
constexpr unsigned NAMETABLE_MASK = 0x03;
/** 一个图块背景要读的图案字节数：低位平面与高位平面。 */
constexpr std::uint8_t PATTERNS_PER_TILE = 2;
/** 图案地址的位 12：选图案表 1。 */
constexpr std::uint16_t TABLE_BIT = 0x1000;

}  // namespace

void NametablePattern::reset() {
  mask_ = 0;
  tileAddress_ = 0;
  pendingPatterns_ = 0;
  backgroundFetch_ = false;
}

void NametablePattern::writeRegister(std::uint16_t address, std::uint8_t value) {
  static_cast<void>(address);
  mask_ = static_cast<std::uint8_t>(value & 0x0F);
}

void NametablePattern::onVideoAddress(std::uint16_t address) {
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

std::uint16_t NametablePattern::remapVideoRead(std::uint16_t address) {
  if (!backgroundFetch_ || address >= PATTERN_END) return address;
  const unsigned nametable = (tileAddress_ >> NAMETABLE_SHIFT) & NAMETABLE_MASK;
  return ((mask_ >> nametable) & 1U) != 0 ? static_cast<std::uint16_t>(address | TABLE_BIT) : address;
}

std::size_t NametablePattern::bankSize(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return 0;
}

unsigned NametablePattern::bank(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return 0;
}

std::vector<contracts::hardware::CircuitStateField> NametablePattern::state() const { return {{"mask", mask_, "各名称表的“读图案表 1”开关，位 n 对应名称表 n"}}; }

}  // namespace ember::logic::hardware::mapper_chips
