/*
 * ------------------------------------------------------------------------
 * 名称：nametable-font.cpp
 * 说明：字库显示电路的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/mapper-chips/nametable-font/nametable-font.hpp"

namespace ember::logic::hardware::mapper_chips {

namespace {

/** 图案表与名称表的分界：$2000 以下是图案表。 */
constexpr std::uint16_t PATTERN_END = 0x2000;
/** 名称表页内属性表的起点：偏移 $3C0 及以上是属性字节。 */
constexpr std::uint16_t ATTRIBUTE_OFFSET = 0x3C0;
constexpr std::uint16_t PAGE_MASK = 0x3FF;
/** 一个图块背景要读的图案字节数：低位平面与高位平面。 */
constexpr std::uint8_t PATTERNS_PER_TILE = 2;
/** 名称表页 1 的起点：字库页的号放在这一页里与图块同位置的字节里。 */
constexpr std::uint16_t PAGE_ONE = 0x2400;
/** 方式编号。 */
constexpr std::uint8_t MODE_OFF = 0;
constexpr std::uint8_t MODE_SINGLE_PLANE = 1;
constexpr std::uint8_t MODE_PAGED_PLANE = 2;
constexpr std::uint8_t MODE_PAGED_MONO = 3;

/** 单平面：图案地址的位 3 选高低两个 64K，其余位折半后落在一个平面里。 */
std::size_t singlePlaneOffset(std::uint16_t address) { return (static_cast<std::size_t>(address & 0x08U) << 13) | ((address & 0x1FF0U) >> 1) | (address & 0x07U); }

}  // namespace

void NametableFont::reset() {
  mode_ = MODE_OFF;
  tileAddress_ = 0;
  pendingPatterns_ = 0;
  backgroundFetch_ = false;
}

void NametableFont::writeRegister(std::uint16_t address, std::uint8_t value) {
  static_cast<void>(address);
  mode_ = value <= MODE_PAGED_MONO ? value : MODE_OFF;
}

void NametableFont::onVideoAddress(std::uint16_t address) {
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

std::optional<std::uint8_t> NametableFont::readVideo(std::uint16_t address, const contracts::hardware::VideoSource& source) {
  if (mode_ == MODE_OFF || address >= PATTERN_END) return std::nullopt;
  const std::uint8_t page = source.nametable(static_cast<std::uint16_t>(PAGE_ONE | (tileAddress_ & PAGE_MASK)));
  if (mode_ == MODE_PAGED_MONO) {
    if (!backgroundFetch_ || page == 1) return std::nullopt;
    if ((address & 0x08U) != 0) return std::uint8_t{0};
    const std::size_t tile = (static_cast<std::size_t>(page & 0x1FU) << 8) | ((address >> 4) & 0xFFU);
    return source.characterRom((tile << 4) | ((page & 0x20U) != 0 ? 0x08U : 0U) | (address & 0x07U));
  }
  if (mode_ == MODE_PAGED_PLANE && backgroundFetch_) {
    const std::size_t high = page & 0x3FU;
    return source.characterRom((high << 11) | ((address & 0xFF0U) >> 1) | (address & 0x07U));
  }
  return source.characterRom(singlePlaneOffset(address));
}

std::size_t NametableFont::bankSize(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return 0;
}

unsigned NametableFont::bank(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return 0;
}

std::vector<contracts::hardware::CircuitStateField> NametableFont::state() const { return {{"mode", mode_, "显示方式（0 关闭，1 单平面，2 字库页单平面，3 字库页单色）"}}; }

}  // namespace ember::logic::hardware::mapper_chips
