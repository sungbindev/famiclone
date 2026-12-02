/*
 * ------------------------------------------------------------------------
 * 名称：ram-card.cpp
 * 说明：苹果类机型 128K 内存卡的实现（见 ram-card.hpp）。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-03
 * 备注：预装的字模按槽号放在内存里：槽号乘 32 是它在 128K 里的偏移。
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/ram-card.hpp"

#include <algorithm>

#include "bootstrap/machines/common/hanzi-library.hpp"

namespace ember::bootstrap {

namespace {

constexpr std::uint16_t HIGH_FIRST = 0xD000;
constexpr std::uint16_t BANK_SPLIT = 0xE000;
constexpr std::size_t BANK_SIZE = 0x1000;
constexpr std::size_t UPPER_FIRST = 0x2000;
constexpr std::uint8_t BLOCK_SELECT_BIT = 0x04;
constexpr std::uint8_t BANK_SELECT_BIT = 0x08;
constexpr std::size_t GLYPH_BYTES = 32;

}  // namespace

RamCard128::RamCard128(unsigned slot) : slot_(slot), memory_(MEMORY_SIZE, 0) {}

void RamCard128::powerOn() {
  std::fill(memory_.begin(), memory_.end(), 0);
  for (const hanzi_library::Glyph& glyph : hanzi_library::GLYPHS) {
    std::copy(glyph.record.begin(), glyph.record.end(), memory_.begin() + static_cast<std::ptrdiff_t>(glyph.slot * GLYPH_BYTES));
  }
  reset();
}

void RamCard128::reset() {
  block_ = 0;
  bank2_ = true;
  readRam_ = false;
  writeRam_ = false;
}

void RamCard128::access(std::uint8_t reg) {
  const std::uint8_t low = reg & 0x0FU;
  if ((low & BLOCK_SELECT_BIT) != 0) {
    // 块号：地址位 1..0 是低两位，地址位 3 是最高位。
    block_ = (low & 3U) | ((low & BANK_SELECT_BIT) >> 1);
    return;
  }
  bank2_ = (low & BANK_SELECT_BIT) == 0;
  // 位 1..0 为 00 与 11 读 RAM，01 与 10 读 ROM；奇数地址允许写，偶数地址禁止写。
  const unsigned mode = low & 3U;
  readRam_ = mode == 0 || mode == 3;
  writeRam_ = (low & 1U) != 0;
}

std::size_t RamCard128::offset(std::uint16_t address) const {
  const std::size_t inBlock = address < BANK_SPLIT ? (bank2_ ? BANK_SIZE : 0U) + (address - HIGH_FIRST) : UPPER_FIRST + (address - BANK_SPLIT);
  return static_cast<std::size_t>(block_) * BLOCK_SIZE + inBlock;
}

}  // namespace ember::bootstrap
