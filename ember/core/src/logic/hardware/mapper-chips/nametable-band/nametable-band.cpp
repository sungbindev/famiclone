/*
 * ------------------------------------------------------------------------
 * 名称：nametable-band.cpp
 * 说明：分带显示电路的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/mapper-chips/nametable-band/nametable-band.hpp"

namespace ember::logic::hardware::mapper_chips {

namespace {

/** 名称表区间：$2000-$2FFF，页内偏移 $3C0 及以上是属性字节。 */
constexpr std::uint16_t NAMETABLE_FIRST = 0x2000;
constexpr std::uint16_t NAMETABLE_END = 0x3000;
constexpr std::uint16_t ATTRIBUTE_OFFSET = 0x3C0;
constexpr std::uint16_t PAGE_MASK = 0x3FF;
/** 带号取名称表地址的位 9-8。 */
constexpr unsigned BAND_SHIFT = 8;
constexpr std::uint16_t BAND_MASK = 0x03;
/** 图案页的大小：4K。 */
constexpr std::size_t PAGE_SIZE = 0x1000;
/** 关闭分带时图案表 1 用的页号。 */
constexpr unsigned PLAIN_PAGE = 1;

}  // namespace

void NametableBand::reset() {
  banded_ = false;
  band_ = 0;
  changed_ = false;
}

void NametableBand::writeRegister(std::uint16_t address, std::uint8_t value) {
  static_cast<void>(address);
  banded_ = value != 0;
}

void NametableBand::onVideoAddress(std::uint16_t address) {
  if (!banded_ || address < NAMETABLE_FIRST || address >= NAMETABLE_END || (address & PAGE_MASK) >= ATTRIBUTE_OFFSET) return;
  const auto band = static_cast<std::uint8_t>((address >> BAND_SHIFT) & BAND_MASK);
  if (band == band_) return;
  band_ = band;
  changed_ = true;
}

bool NametableBand::takeBankChange() {
  const bool changed = changed_;
  changed_ = false;
  return changed;
}

std::size_t NametableBand::bankSize(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(space);
  static_cast<void>(address);
  return PAGE_SIZE;
}

unsigned NametableBand::bank(contracts::hardware::BankSpace space, std::uint16_t address) const {
  static_cast<void>(address);
  if (space != contracts::hardware::BankSpace::Character) return 0;
  return banded_ ? static_cast<unsigned>(band_) * 2U + 1U : PLAIN_PAGE;
}

std::vector<contracts::hardware::CircuitStateField> NametableBand::state() const {
  return {{"banded", banded_ ? 1U : 0U, "分带是否打开"}, {"band", band_, "当前带号（0 到 3）"}};
}

}  // namespace ember::logic::hardware::mapper_chips
