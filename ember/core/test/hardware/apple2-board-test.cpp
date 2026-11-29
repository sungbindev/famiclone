/*
 * ------------------------------------------------------------------------
 * 名称：apple2-board-test.cpp
 * 说明：苹果 II 主板的测试：语言卡的真机写使能时序（连续两次读奇地址、读偶地址禁止、
 *       写访问只换 bank）与浮空总线（没有设备驱动的读返回视频扫描器正在取的字节）。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-30
 * 备注：ROM 内容按偏移填充，读到的值就是 ROM 偏移的低字节；视频用固定的显示来源。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "bootstrap/machines/apple2/apple2-board.hpp"
#include "logic/hardware/disk2/disk2.hpp"
#include "logic/hardware/keyboard-apple2/keyboard-apple2.hpp"
#include "logic/hardware/scheduler/master-scheduler.hpp"
#include "logic/hardware/speaker-1bit/speaker-1bit.hpp"

namespace {

using ember::bootstrap::Apple2Board;
using ember::logic::hardware::Apple2VideoMode;
using ember::logic::hardware::Apple2VideoSource;
using ember::logic::hardware::Disk2;
using ember::logic::hardware::KeyboardApple2;
using ember::logic::hardware::MasterScheduler;
using ember::logic::hardware::Speaker1Bit;
namespace hw = ember::contracts::hardware;
namespace d2 = ember::logic::hardware::disk2;

/** 磁带线：只记输出电平。 */
class FakeTapeLine final : public hw::TapeLine {
 public:
  bool level() override { return false; }
  void drive(bool high) override { driven.push_back(high); }
  void setComparator(const hw::TapeComparator&) override {}
  void setEdgeListener(std::function<void(bool, std::uint32_t)>) override {}

  std::vector<bool> driven;
};

/** 磁盘认盘函数：测试不认任何镜像。 */
std::optional<d2::Format> chooseNone(std::span<const std::uint8_t> /*image*/) { return std::nullopt; }

/** 视频来源：主存字节等于地址低字节，显示开关固定。 */
class FakeVideoSource final : public Apple2VideoSource {
 public:
  Apple2VideoMode videoMode() const override { return mode; }
  std::uint8_t readVideoByte(std::uint16_t address) const override { return static_cast<std::uint8_t>(address & 0xFFU); }

  Apple2VideoMode mode;
};

struct Rig {
  Rig()
      : keyboard(ember::logic::hardware::Apple2KeyboardModel::AppleII),
        disk(scheduler, 56.0, 14'318'180, chooseNone),
        speaker(14'318'180.0, 44100),
        board(makeRom(), bootProm, scheduler, keyboard, disk, speaker, tape, 14) {
    board.reset(true);
  }

  static std::vector<std::uint8_t> makeRom() {
    std::vector<std::uint8_t> rom(Apple2Board::ROM_SIZE);
    for (std::size_t index = 0; index < rom.size(); ++index) rom[index] = static_cast<std::uint8_t>(index & 0xFFU);
    return rom;
  }

  std::uint8_t read(std::uint16_t address) { return board.read(address).value; }

  MasterScheduler scheduler;
  KeyboardApple2 keyboard;
  Disk2 disk;
  Speaker1Bit speaker;
  FakeTapeLine tape;
  std::array<std::uint8_t, 256> bootProm{};
  Apple2Board board;
};

// ---------------------------------------------------------------- 语言卡

TEST(Apple2BoardLanguageCard, TwoConsecutiveOddReadsEnableRamWrites) {
  Rig rig;
  rig.read(0xC083);  // 读奇地址一次：读 RAM，还没开写允许
  EXPECT_TRUE(rig.board.switches().lcReadRam);
  EXPECT_FALSE(rig.board.switches().lcWriteRam);
  rig.board.write(0xD000, 0x5A);
  EXPECT_EQ(rig.read(0xD000), rig.board.languageCard()[0x1000]) << "写允许没开，写入被忽略";
  rig.read(0xC083);  // 连续第二次读奇地址：打开写允许
  EXPECT_TRUE(rig.board.switches().lcWriteRam);
  rig.board.write(0xD000, 0x5A);
  EXPECT_EQ(rig.read(0xD000), 0x5A);
}

TEST(Apple2BoardLanguageCard, EvenReadDisablesWritesImmediately) {
  Rig rig;
  rig.read(0xC083);
  rig.read(0xC083);
  ASSERT_TRUE(rig.board.switches().lcWriteRam);
  rig.read(0xC080);  // 读偶地址：立即禁止写并清零计数
  EXPECT_FALSE(rig.board.switches().lcWriteRam);
  rig.read(0xC083);  // 只读一次奇地址还不行
  EXPECT_FALSE(rig.board.switches().lcWriteRam);
  rig.read(0xC083);
  EXPECT_TRUE(rig.board.switches().lcWriteRam);
}

TEST(Apple2BoardLanguageCard, WriteAccessOnlyChangesTheBank) {
  Rig rig;
  rig.read(0xC083);
  rig.read(0xC083);
  ASSERT_TRUE(rig.board.switches().lcWriteRam);
  ASSERT_TRUE(rig.board.switches().lcBank2);
  rig.board.write(0xC08B, 0);  // 写访问：bank 1、按位读 RAM，但不改读模式与写允许
  EXPECT_FALSE(rig.board.switches().lcBank2);
  EXPECT_TRUE(rig.board.switches().lcReadRam) << "写访问不改读模式";
  EXPECT_TRUE(rig.board.switches().lcWriteRam) << "写访问不清写允许";
  // bank 1 的 $D000 是语言卡存储偏移 0。
  rig.board.write(0xD000, 0x3C);
  EXPECT_EQ(rig.board.languageCard()[0], 0x3C);
}

TEST(Apple2BoardLanguageCard, OddReadAfterEvenReadNeedsTwoAgain) {
  Rig rig;
  rig.read(0xC081);  // 读 ROM、奇地址计数 1
  rig.read(0xC082);  // 偶地址清零
  rig.read(0xC081);
  EXPECT_FALSE(rig.board.switches().lcWriteRam);
  rig.read(0xC081);
  EXPECT_TRUE(rig.board.switches().lcWriteRam);
}

// ---------------------------------------------------------------- 浮空总线

TEST(Apple2BoardFloatingBus, UndrivenReadsReturnTheVideoScannerByte) {
  Rig rig;
  FakeVideoSource source;
  ember::logic::hardware::VideoApple2 video(rig.scheduler, source, 912, 2);
  video.reset(true);
  rig.board.setVideo(&video);
  // 未接设备的 I/O、空槽与扩展 ROM 区读到的都是扫描器此刻的字节。
  for (std::uint16_t address : {std::uint16_t{0xC030}, std::uint16_t{0xC050}, std::uint16_t{0xC070}, std::uint16_t{0xC100}, std::uint16_t{0xC800}}) {
    EXPECT_EQ(rig.read(address), video.floatingBusByte()) << "地址 " << std::hex << address;
  }
  // 时钟推进后扫描器换了地址，读到的字节跟着变。
  rig.scheduler.advance(14 * 30);
  EXPECT_EQ(rig.read(0xC800), video.floatingBusByte());
  // 游戏输入只驱动位 7，低 7 位浮空：按键 0 没按时位 7 为 0。
  const std::uint8_t input = rig.read(0xC061);
  EXPECT_EQ(input, static_cast<std::uint8_t>(video.floatingBusByte() & 0x7FU));
  // 没接视频时浮空总线读 0。
  Rig bare;
  EXPECT_EQ(bare.read(0xC800), 0);
}

TEST(Apple2BoardFloatingBus, PeekHasNoSideEffects) {
  Rig rig;
  const bool before = rig.board.switches().text;
  rig.board.peek(0xC051);  // 图形开关：peek 不翻转
  EXPECT_EQ(rig.board.switches().text, before);
  const std::size_t drivenBefore = rig.tape.driven.size();
  rig.board.peek(0xC020);
  EXPECT_EQ(rig.tape.driven.size(), drivenBefore);
}

}  // namespace