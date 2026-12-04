/*
 * ------------------------------------------------------------------------
 * 名称：mouse-ps2-test.cpp
 * 说明：直接接在输入口线上的 PS/2 鼠标的测试：用主机的口线电平按 PS/2 协议发命令，核对应答与三字节的包、
 *       X 先的变体、被新请求取消的回应把位移退回。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：时间以 CPU 周期计：主机拉低数据线后 40 个周期鼠标开始给时钟，每个脉冲 160 个周期，上升沿在脉冲开始后 80 个周期；
 *       回应在命令收完之后 400 个周期开始，每个字节占 1960 个周期，每位占 160 个周期。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <array>
#include <cstdint>

#include "logic/hardware/mouse-ps2/mouse-ps2.hpp"

namespace {

using ember::logic::hardware::MousePs2;

constexpr std::uint64_t REQUEST_DELAY = 40;
constexpr std::uint64_t PERIOD = 160;
constexpr std::uint64_t HALF_PERIOD = 80;
constexpr std::uint64_t REPLY_DELAY = 400;
constexpr std::uint64_t FRAME_CYCLES = PERIOD * 11 + 200;

/** 主机发一个命令（起始位、8 位数据、奇校验、停止位），返回回应第一个字节开始的时刻。 */
std::uint64_t sendCommand(MousePs2& mouse, std::uint8_t command, std::uint64_t start) {
  unsigned ones = 0;
  for (unsigned bit = 0; bit < 8; ++bit) ones += (command >> bit) & 1U;
  const bool parity = (ones & 1U) == 0;
  mouse.write(0x00, start);
  for (unsigned index = 1; index <= 11; ++index) {
    bool level = true;
    if (index == 1) level = false;
    else if (index <= 9) level = ((command >> (index - 2)) & 1U) != 0;
    else if (index == 10) level = parity;
    const std::uint64_t rise = start + REQUEST_DELAY + (index - 1) * PERIOD + HALF_PERIOD;
    mouse.write(level ? 0x01 : 0x00, rise - 1);
  }
  const std::uint64_t acknowledged = start + REQUEST_DELAY + 11 * PERIOD + HALF_PERIOD;
  mouse.write(0x05, acknowledged + 1);
  return acknowledged + REPLY_DELAY;
}

/** 从 replyStart 起读回应的第 index 个字节，数据线为低表示 0；校验位错了返回 0x100。 */
unsigned readReplyByte(MousePs2& mouse, std::uint64_t replyStart, unsigned index) {
  const std::uint64_t frame = replyStart + index * FRAME_CYCLES;
  unsigned value = 0;
  unsigned ones = 0;
  for (unsigned bit = 1; bit <= 8; ++bit) {
    const bool low = mouse.read(frame + bit * PERIOD + HALF_PERIOD);
    if (!low) {
      value |= 1U << (bit - 1);
      ++ones;
    }
  }
  const bool parityLow = mouse.read(frame + 9 * PERIOD + HALF_PERIOD);
  const bool expectedLow = (ones & 1U) != 0;
  return parityLow == expectedLow ? value : 0x100U;
}

TEST(MousePs2, ReadDataAnswersWithAcknowledgeAndAThreeByteTheStatusByteTheYCountAndTheXCount) {
  MousePs2 mouse;
  mouse.move(20, 10, MousePs2::BUTTON_LEFT, 0);
  const std::uint64_t replyStart = sendCommand(mouse, 0xEB, 40000);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 0), 0xFAU) << "应答";
  EXPECT_EQ(readReplyByte(mouse, replyStart, 1), 0x1AU) << "状态字节：位 3、左键位 1、纵向计数为负（向下）的符号位 4";
  EXPECT_EQ(readReplyByte(mouse, replyStart, 2), 0xF6U) << "纵向计数向上为正，向下 10 就是 -10";
  EXPECT_EQ(readReplyByte(mouse, replyStart, 3), 20U) << "横向计数";
}

TEST(MousePs2, TheXFirstVariantSendsTheNegatedXCountFirstThenTheNegatedYCount) {
  MousePs2 mouse(true);
  mouse.move(20, 10, MousePs2::BUTTON_RIGHT, 0);
  const std::uint64_t replyStart = sendCommand(mouse, 0xEB, 40000);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 0), 0xFAU);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 1), 0x19U) << "状态字节：位 3、右键位 0、第一个计数为负的符号位 4";
  EXPECT_EQ(readReplyByte(mouse, replyStart, 2), 0xECU) << "先放横向计数取反，-20";
  EXPECT_EQ(readReplyByte(mouse, replyStart, 3), 10U) << "再放纵向计数取反，+10";
}

TEST(MousePs2, ResetAnswersWithAcknowledgeThePowerOnResultAndTheDeviceNumber) {
  MousePs2 mouse;
  const std::uint64_t replyStart = sendCommand(mouse, 0xFF, 1000);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 0), 0xFAU);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 1), 0xAAU);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 2), 0x00U);
}

TEST(MousePs2, ResetDropsTheMovementNotSentYet) {
  MousePs2 mouse;
  mouse.move(20, 10, 0, 0);
  const std::uint64_t resetReply = sendCommand(mouse, 0xFF, 40000);
  const std::uint64_t replyStart = sendCommand(mouse, 0xEB, resetReply + 4 * FRAME_CYCLES);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 2), 0U);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 3), 0U);
}

TEST(MousePs2, ANewRequestCancelsTheQueuedReplyAndGivesItsMovementBack) {
  MousePs2 mouse;
  mouse.move(20, 0, 0, 0);
  sendCommand(mouse, 0xEB, 40000);
  const std::uint64_t replyStart = sendCommand(mouse, 0xEB, 40000 + 2500);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 0), 0xFAU);
  EXPECT_EQ(readReplyByte(mouse, replyStart, 3), 20U) << "第一个回应没送完就被取消，位移还在第二个回应里";
}

TEST(MousePs2, TheMovementIsReleasedOverAboutAFrameSoTwoReadsBothSeeSome) {
  MousePs2 mouse;
  mouse.move(100, 0, 0, 0);
  const std::uint64_t firstStart = sendCommand(mouse, 0xEB, 10000);
  const unsigned first = readReplyByte(mouse, firstStart, 3);
  const std::uint64_t secondStart = sendCommand(mouse, 0xEB, 30000);
  const unsigned second = readReplyByte(mouse, secondStart, 3);
  EXPECT_GT(first, 0U);
  EXPECT_GT(second, 0U);
  EXPECT_LT(first, 100U) << "第一次只放出了一部分";
  EXPECT_EQ(first + second, 100U) << "两次合起来正好是全部位移";
}

}  // namespace
