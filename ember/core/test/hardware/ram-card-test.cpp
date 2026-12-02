/*
 * ------------------------------------------------------------------------
 * 名称：ram-card-test.cpp
 * 说明：128K 内存卡的测试：内存块的选择、bank 与读写开关、上电预装的汉字库、复位保留内存。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-03
 * 备注：槽 4，设备选择地址是 $C0C0-$C0CF，传给卡的偏移是 $C000 起的低 8 位。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <cstdint>

#include "bootstrap/machines/common/ram-card.hpp"

namespace {

using ember::bootstrap::RamCard128;

constexpr std::uint8_t BANK2_READ_WRITE = 0xC3;
constexpr std::uint8_t BANK2_READ_ROM = 0xC2;
constexpr std::uint8_t BANK1_READ_WRITE = 0xCB;
constexpr std::uint8_t BLOCK_SELECT_BASE = 0xC4;

TEST(RamCard128, OwnsOnlyItsSlotsDeviceSelectAddresses) {
  const RamCard128 card(4);
  EXPECT_TRUE(card.ownsRegister(0xC0));
  EXPECT_TRUE(card.ownsRegister(0xCF));
  EXPECT_FALSE(card.ownsRegister(0xB0));
  EXPECT_FALSE(card.ownsRegister(0xD0));
}

TEST(RamCard128, ReadsAndWritesFollowTheLanguageCardRules) {
  RamCard128 card(4);
  card.powerOn();
  EXPECT_FALSE(card.readsRam());
  EXPECT_FALSE(card.writesRam());
  card.access(BANK2_READ_WRITE);
  EXPECT_TRUE(card.readsRam());
  EXPECT_TRUE(card.writesRam());
  card.write(0xD000, 0x5A);
  EXPECT_EQ(card.read(0xD000), 0x5A);
  // 偶数地址：读 ROM 且禁止写
  card.access(BANK2_READ_ROM);
  EXPECT_FALSE(card.readsRam());
  EXPECT_FALSE(card.writesRam());
  // bank 1 与 bank 2 各有自己的 4K
  card.access(BANK1_READ_WRITE);
  EXPECT_NE(card.read(0xD000), 0x5A);
  card.write(0xD000, 0x3C);
  card.access(BANK2_READ_WRITE);
  EXPECT_EQ(card.read(0xD000), 0x5A);
  // $E000-$FFFF 不分 bank
  card.write(0xE000, 0x77);
  card.access(BANK1_READ_WRITE);
  EXPECT_EQ(card.read(0xE000), 0x77);
}

TEST(RamCard128, BlockSelectUsesAddressBitsOneZeroAndThree) {
  RamCard128 card(4);
  card.powerOn();
  card.access(BANK2_READ_WRITE);
  // 块号 = 地址位 1..0 加地址位 3 左移一位：$C0C4-$C0C7 是块 0-3，$C0CC-$C0CF 是块 4-7
  for (unsigned block = 0; block < RamCard128::BLOCK_COUNT; ++block) {
    const std::uint8_t reg = static_cast<std::uint8_t>(BLOCK_SELECT_BASE + (block & 3U) + ((block & 4U) != 0 ? 8U : 0U));
    card.access(reg);
    EXPECT_EQ(card.block(), block);
    card.write(0xD000, static_cast<std::uint8_t>(0xA0 + block));
  }
  for (unsigned block = 0; block < RamCard128::BLOCK_COUNT; ++block) {
    card.access(static_cast<std::uint8_t>(BLOCK_SELECT_BASE + (block & 3U) + ((block & 4U) != 0 ? 8U : 0U)));
    EXPECT_EQ(card.read(0xD000), 0xA0 + block) << "每块各有自己的内容";
  }
  // 选块不改读写开关
  EXPECT_TRUE(card.readsRam());
  EXPECT_TRUE(card.writesRam());
}

TEST(RamCard128, PowerOnPreloadsTheHanziLibraryAtTheSlotOfEachCode) {
  RamCard128 card(4);
  card.powerOn();
  // 汉字码 $97 $F6（“文”）：E = $97，D = $F6；
  // 组 = (E & $1F) >> 2 = 5，段 = (E & $1F) & 3 = 3，行 = D & $1F = 22，序 = (D >> 5) & 3 = 3
  constexpr std::size_t slot = 5 * 512 + 3 * 128 + 22 * 4 + 3;
  const auto& memory = card.memory();
  EXPECT_EQ(memory[slot * 32], 0) << "记录的第 0 列留空";
  EXPECT_EQ(memory[slot * 32 + 1], 0);
  bool anyPixel = false;
  for (std::size_t i = 2; i < 32; ++i) anyPixel = anyPixel || memory[slot * 32 + i] != 0;
  EXPECT_TRUE(anyPixel);
  // 经总线看到的位置一致：块 5、段 3 在 $F000 起的 4K，行 22、序 3
  card.access(0xCD);
  card.access(BANK2_READ_WRITE);
  EXPECT_EQ(card.read(0xF000 + 22 * 128 + 3 * 32 + 2), memory[slot * 32 + 2]);
}

TEST(RamCard128, SoftResetKeepsMemoryAndTurnsTheCardOff) {
  RamCard128 card(4);
  card.powerOn();
  card.access(0xCD);
  card.access(BANK1_READ_WRITE);
  card.write(0xD000, 0x42);
  card.reset();
  EXPECT_FALSE(card.readsRam());
  EXPECT_FALSE(card.writesRam());
  EXPECT_EQ(card.block(), 0U);
  card.access(0xCD);
  card.access(BANK1_READ_WRITE);
  EXPECT_EQ(card.read(0xD000), 0x42);
}

}  // namespace
