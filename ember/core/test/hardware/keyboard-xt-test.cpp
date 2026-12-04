/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-xt-test.cpp
 * 说明：XT 键盘的测试：每帧同步选出扫描码最小的键、松开码只报一次、两个半字节的命令与读出值、扩展键与原键共用扫描码。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <cstdint>

#include "logic/hardware/keyboard-xt/keyboard-xt.hpp"

namespace {

using ember::logic::hardware::KeyboardXt;

TEST(KeyboardXt, TheSmallestScanCodeOfTheHeldKeysIsReported) {
  KeyboardXt keyboard;
  keyboard.setKey("KeyA", true);
  keyboard.setKey("Digit1", true);
  keyboard.sync();
  EXPECT_TRUE(keyboard.reporting());
  EXPECT_EQ(keyboard.scanCode(), 0x02) << "1 的扫描码 $02 比 A 的 $1E 小";
}

TEST(KeyboardXt, ReleasingAKeyReportsItsBreakCodeOnceAndThenNothing) {
  KeyboardXt keyboard;
  keyboard.setKey("KeyA", true);
  keyboard.sync();
  keyboard.setKey("KeyA", false);
  keyboard.sync();
  EXPECT_TRUE(keyboard.reporting());
  EXPECT_EQ(keyboard.scanCode(), 0x9E) << "松开码是扫描码加位 7";
  keyboard.sync();
  EXPECT_FALSE(keyboard.reporting()) << "松开码只报一次";
  keyboard.setKey("KeyB", true);
  keyboard.sync();
  EXPECT_FALSE(keyboard.reporting()) << "松开码之后的那一帧什么也不报";
  keyboard.sync();
  EXPECT_TRUE(keyboard.reporting());
  EXPECT_EQ(keyboard.scanCode(), 0x30);
}

TEST(KeyboardXt, TheTwoNibblesAreAskedForWithTheCommands05And07AndReadInvertedFrom4017) {
  KeyboardXt keyboard;
  keyboard.setKey("KeyA", true);
  keyboard.sync();
  keyboard.write(0x05);
  EXPECT_EQ(keyboard.read4017(), 0x1D) << "高半字节 $1：取反后右移 3 位";
  EXPECT_EQ(keyboard.read4016(), 0x00) << "只要过一个半字节，握手位还没有置位";
  keyboard.write(0x07);
  EXPECT_EQ(keyboard.read4017(), 0x02) << "低半字节 $E：取反后左移 1 位只留低 4 位，最高位为 1 时位 4 为 0";
  EXPECT_EQ(keyboard.read4016(), 0x02) << "两个半字节都要过之后位 1 置位";
  keyboard.write(0x06);
  EXPECT_EQ(keyboard.read4016(), 0x00);
  EXPECT_EQ(keyboard.read4017(), 0x00) << "空闲时读不到半字节";
}

TEST(KeyboardXt, NothingIsReadWhileThereIsNoReport) {
  KeyboardXt keyboard;
  keyboard.write(0x05);
  EXPECT_EQ(keyboard.read4017(), 0x00);
}

TEST(KeyboardXt, ExtendedKeysShareTheScanCodeOfTheirPlainKeys) {
  KeyboardXt keyboard;
  EXPECT_TRUE(keyboard.setKey("ArrowUp", true));
  keyboard.sync();
  EXPECT_EQ(keyboard.scanCode(), 0x48) << "方向键上与小键盘 8 共用扫描码";
  EXPECT_FALSE(keyboard.setKey("MediaPlay", true));
}

}  // namespace
