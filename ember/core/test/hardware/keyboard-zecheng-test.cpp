/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-zecheng-test.cpp
 * 说明：泽诚类键盘的测试：泽诚写法与金旺写法的行列移动、读出的极性、行号超出时读不到键、键位表。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <cstdint>

#include "logic/hardware/keyboard-zecheng/keyboard-zecheng.hpp"

namespace {

using ember::logic::hardware::KeyboardZecheng;

constexpr std::uint8_t BIT = KeyboardZecheng::DATA_MASK;

/** 从当前列起读 count 次，返回按下的列号集合（位 n 对应第 n 次读）。 */
unsigned readRow(KeyboardZecheng& keyboard, unsigned count = 8) {
  unsigned pressed = 0;
  for (unsigned index = 0; index < count; ++index) {
    if (keyboard.read() == BIT) pressed |= 1U << index;
  }
  return pressed;
}

TEST(KeyboardZecheng, TheZechengWriteGoesBackToRowZeroAndEachReadReturnsTheNextKeyAsOne) {
  KeyboardZecheng keyboard;
  keyboard.setKey("KeyA", true);
  keyboard.setKey("Digit1", true);
  keyboard.write(0x00);
  EXPECT_EQ(readRow(keyboard), 0b00001010U) << "第 0 行的 A 在第 1 列，1 在第 3 列";
  EXPECT_EQ(keyboard.read(), 0) << "第 8 次之后没有键";
}

TEST(KeyboardZecheng, TheZechengStepMovesToTheNextRowOnlyWhileDisarmed) {
  KeyboardZecheng keyboard;
  keyboard.setKey("KeyD", true);
  keyboard.write(0x05);
  keyboard.write(0x03);
  EXPECT_EQ(keyboard.row(), 1U);
  EXPECT_EQ(readRow(keyboard), 0b00000010U) << "第 1 行的 D 在第 1 列";
  keyboard.write(0x00);
  keyboard.write(0x03);
  EXPECT_EQ(keyboard.row(), 0U) << "上膛时 $03 不下移，只让列回到 0";
  keyboard.write(0x06);
  EXPECT_EQ(keyboard.row(), 1U) << "上膛时 $06 下移";
}

TEST(KeyboardZecheng, TheColumnRewindsWith02And07) {
  KeyboardZecheng keyboard;
  keyboard.setKey("KeyZ", true);
  keyboard.write(0x00);
  readRow(keyboard, 3);
  EXPECT_EQ(keyboard.column(), 3U);
  keyboard.write(0x02);
  EXPECT_EQ(keyboard.column(), 0U);
  readRow(keyboard, 3);
  keyboard.write(0x07);
  EXPECT_EQ(readRow(keyboard, 1), 1U) << "列回到 0，又读到第 0 行第 0 列的 Z";
}

TEST(KeyboardZecheng, RowsPastTheLastOneWrapAroundAndCannotBeRead) {
  KeyboardZecheng keyboard;
  keyboard.setKey("F1", true);
  keyboard.write(0x05);
  for (int index = 0; index < 11; ++index) keyboard.write(0x03);
  EXPECT_EQ(keyboard.row(), 11U);
  EXPECT_EQ(readRow(keyboard), 0U) << "第 11 行以上没有键";
  keyboard.write(0x03);
  keyboard.write(0x03);
  EXPECT_EQ(keyboard.row(), 0U) << "超过第 12 行回到第 0 行";
}

TEST(KeyboardZecheng, KingwonKeysReadAsZeroAndIdleReadsAsOne) {
  KeyboardZecheng keyboard(KeyboardZecheng::Protocol::Kingwon);
  keyboard.setKey("KeyA", true);
  keyboard.write(0x07);
  EXPECT_EQ(keyboard.read(), BIT) << "第 0 行第 0 列的 Z 没按，位 1 为 1";
  EXPECT_EQ(keyboard.read(), 0) << "第 1 列的 A 按下，位 1 为 0";
}

TEST(KeyboardZecheng, KingwonUsesItsOwnStrobes) {
  KeyboardZecheng keyboard(KeyboardZecheng::Protocol::Kingwon);
  keyboard.setKey("KeyC", true);
  keyboard.write(0x07);
  keyboard.write(0x05);
  EXPECT_EQ(keyboard.row(), 1U);
  static_cast<void>(keyboard.read());
  static_cast<void>(keyboard.read());
  EXPECT_EQ(keyboard.column(), 2U);
  keyboard.write(0x04);
  EXPECT_EQ(keyboard.column(), 0U);
  EXPECT_EQ(keyboard.read(), 0) << "第 1 行第 0 列的 C 按下";
  keyboard.write(0x03);
  EXPECT_EQ(keyboard.row(), 1U) << "泽诚的 $03 对金旺写法没有意义";
}

TEST(KeyboardZecheng, KingwonCannotReadPastRowNine) {
  KeyboardZecheng keyboard(KeyboardZecheng::Protocol::Kingwon);
  keyboard.setKey("NumpadAdd", true);
  keyboard.write(0x07);
  for (int index = 0; index < 10; ++index) keyboard.write(0x05);
  EXPECT_EQ(keyboard.row(), 10U);
  EXPECT_EQ(readRow(keyboard), 0b11111111U) << "第 10 行读不到键，位 1 恒为 1";
  EXPECT_EQ(keyboard.column(), 0U) << "读不到键时列号不动";
}

TEST(KeyboardZecheng, LeftAndRightModifiersAreTheSameKeyAndUnknownKeysAreRefused) {
  KeyboardZecheng keyboard;
  EXPECT_TRUE(keyboard.setKey("ShiftRight", true));
  keyboard.write(0x00);
  EXPECT_EQ(readRow(keyboard), 0b00010000U);
  EXPECT_TRUE(keyboard.setKey("ShiftRight", false));
  EXPECT_FALSE(keyboard.setKey("MediaPlay", true));
  keyboard.releaseAll();
  keyboard.write(0x00);
  keyboard.write(0x02);
  EXPECT_EQ(readRow(keyboard), 0U);
}

}  // namespace
