/*
 * ------------------------------------------------------------------------
 * 名称：disk2-test.cpp
 * 说明：Disk II 软驱控制器 LSS 语义的测试：读头位窗口与锁存保持、马达停转时锁存保持、
 *       检写保护把锁存器饱和、移位态自由逐位写与写回镜像、.woz 盘的弱位、
 *       长时间不访问后的重新同步。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-30
 * 备注：用一位一拍的调度器与全 0 磁道的半字节镜像构造确定的位序列，逐位核对时序机的行为；
 *       认盘函数直接给出测试格式（.nib 布局、每道 53248 位），不经过真实镜像的格式识别；
 *       马达在构造时打开（时刻 0），此后位序号就等于时钟拍数。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "logic/hardware/disk2/disk2.hpp"
#include "logic/hardware/floppy-drive/standard-floppy-drive.hpp"
#include "logic/hardware/scheduler/master-scheduler.hpp"

namespace {

using ember::logic::hardware::Disk2;
using ember::logic::hardware::MasterScheduler;
using ember::logic::hardware::StandardFloppyDrive;
namespace hw = ember::contracts::hardware;
namespace d2 = ember::logic::hardware::disk2;

/** 寄存器编号（与 Apple 的 $C0E0-$C0EF 对应）。 */
constexpr unsigned MOTOR_OFF = 8;
constexpr unsigned MOTOR_ON = 9;
constexpr unsigned Q6_LOW = 12;
constexpr unsigned Q6_HIGH = 13;
constexpr unsigned Q7_LOW = 14;
constexpr unsigned Q7_HIGH = 15;

/** 测试磁道一圈的位数：前 32768 位（4096 个半字节）是镜像内容，其后按同步字节的样子补齐。 */
constexpr std::size_t TEST_RING_BITS = d2::NIBBLE_TRACK_BYTES * 8;

d2::Format testFormat() {
  d2::Format format;
  format.trackCount = 35;
  format.sectorsPerTrack = 16;
  format.trackBits = TEST_RING_BITS;
  format.layout = d2::Layout::nibble;
  return format;
}

std::optional<d2::Format> chooseTest(std::span<const std::uint8_t> /*image*/) { return testFormat(); }

/** 全 0 半字节镜像：每道 4096 个半字节（trackBytes）；磁道展开后不足一圈的部分按同步字节的样子补齐。 */
std::vector<std::uint8_t> zeroImage() { return std::vector<std::uint8_t>(35 * 4096, 0); }

/** 按真机语义逐位算出磁道在某一时刻应读到的锁存器值（非 .woz 盘没有弱位）：
 *  读头位进 4 位窗口，窗口非 0 时输出前一个位，全 0 时输出 0。 */
std::uint8_t expectedLatch(const std::vector<unsigned>& bits, long long bitCount) {
  unsigned window = 0;
  unsigned shift = 0;
  unsigned latch = 0;
  int delay = 0;
  for (long long index = 0; index < bitCount; ++index) {
    window = ((window << 1) | bits[static_cast<std::size_t>(index) % bits.size()]) & 0x0FU;
    const unsigned out = window != 0 ? (window >> 1) & 1U : 0U;
    shift = ((shift << 1) | out) & 0xFFU;
    if (delay > 0) {
      delay -= 4;
      if (delay < 0) delay = 0;
      if (shift == 0) delay += 4;
    }
    if (delay == 0) {
      latch = shift;
      if ((shift & 0x80U) != 0) {
        delay = 7;
        shift = 0;
      }
    }
  }
  return static_cast<std::uint8_t>(latch);
}

struct Rig {
  Rig() : disk(scheduler, 1.0, 1'000'000, chooseTest) {
    drive.insertImage(zeroImage(), false, "test.nib");
    disk.attachDrive(&drive);
    disk.reset(true);
    disk.read(MOTOR_ON);
  }

  /** 读数据锁存器（Q6L 的偶地址）。 */
  std::uint8_t latch() { return disk.read(Q6_LOW).value(); }

  MasterScheduler scheduler;
  StandardFloppyDrive drive;
  Disk2 disk;
};

// ---------------------------------------------------------------- 读

TEST(Disk2Lss, ReadShiftsZeroBitsDeterministicallyWithoutWeakBits) {
  Rig rig;
  // 镜像全 0：磁道开头 32768 位全 0。非 .woz 盘没有弱位，逐位读出的锁存器与逐位模型一致。
  const std::vector<unsigned> zeros(TEST_RING_BITS, 0);
  for (long long bit = 1; bit <= 300; ++bit) {
    rig.scheduler.advance(1);
    EXPECT_EQ(rig.latch(), expectedLatch(zeros, bit)) << "位 " << bit;
  }
}

TEST(Disk2Lss, MotorOffHoldsTheLatchAndWriteProtectCheck) {
  Rig rig;
  rig.disk.read(MOTOR_OFF);  // 马达关：延迟停转
  rig.scheduler.advance(2'000'000);  // 超过延迟，真正停转（停转前盘片照常转，锁存器更新到停转那一刻）
  const std::uint8_t held = rig.latch();
  rig.scheduler.advance(500'000);
  EXPECT_EQ(rig.latch(), held) << "马达停转后数据寄存器保持现状";
  rig.disk.read(Q6_HIGH);
  EXPECT_EQ(rig.latch(), held) << "停转时检写保护也不改锁存器";
  rig.disk.read(MOTOR_ON);
  rig.drive.setWriteProtected(true);
  rig.disk.read(Q6_HIGH);
  EXPECT_EQ(rig.latch(), 0xFF) << "转动中检写保护：写保护盘饱和为全 1";
  rig.drive.setWriteProtected(false);
  rig.disk.read(Q6_HIGH);
  EXPECT_EQ(rig.latch(), 0x00) << "没贴写保护饱和为全 0";
}

TEST(Disk2Lss, LongGapResyncsInsteadOfReplayingTheWholeTrack) {
  Rig rig;
  // 先用检写保护把锁存器置成可辨认的 FF。
  rig.drive.setWriteProtected(true);
  rig.disk.read(Q6_HIGH);
  ASSERT_EQ(rig.latch(), 0xFF);
  rig.drive.setWriteProtected(false);
  // 隔 300 位再读：只补最后 100 位（位 200 到 299，全在 0 区），保持计时被清零，
  // 锁存器逐位跟随移位器变成 0；若从头重放或不动，FF 会被全 0 区的延长保持留住。
  rig.scheduler.advance(300);
  EXPECT_EQ(rig.latch(), 0x00) << "重新同步应清掉旧锁存器";
}

// ---------------------------------------------------------------- 写

TEST(Disk2Lss, ShiftWritePutsBitsOnTheTrackAndWritesBack) {
  Rig rig;
  rig.disk.read(Q7_HIGH);  // 写模式
  rig.disk.write(Q6_HIGH, 0xD5);  // 装入态：数据进锁存器与移位器
  rig.disk.read(Q6_LOW);  // 切到移位态，此刻在位 0
  rig.scheduler.advance(8);  // 自由移出 8 位：位 0 到 7 写成 D5
  rig.disk.write(Q6_HIGH, 0xAA);  // 装入下一个字节（位 8）
  rig.disk.read(Q6_LOW);
  rig.scheduler.advance(8);  // 位 8 到 15 写成 AA
  rig.scheduler.advance(1);  // 移位器已空：位 16 写 0
  rig.disk.read(Q7_LOW);  // 离开写模式：磁道转成半字节写回镜像
  const std::vector<std::uint8_t>& image = rig.drive.image();
  // 写过的 17 位是 11010101 10101010 0：从第一个 1 位起每 8 位一个半字节。
  EXPECT_EQ(image[0], 0xD5);
  EXPECT_EQ(image[1], 0xAA);
  EXPECT_EQ(image[2], 0xFF) << "写过的内容不足整道时用 FF 补在后面";
  EXPECT_EQ(image[15], 0xFF);
}

TEST(Disk2Lss, WriteModeShiftsEvenWhileLoadModeIsHeld) {
  Rig rig;
  rig.disk.read(Q7_HIGH);
  rig.disk.write(Q6_HIGH, 0xD5);  // 装入态保持不切换回 Q6L
  rig.scheduler.advance(8);  // 真机写磁头不停：装入态也照常移出这 8 位
  rig.disk.read(Q7_LOW);
  const std::vector<std::uint8_t>& image = rig.drive.image();
  EXPECT_EQ(image[0], 0xD5) << "写模式下移位与 Q6 无关，装入态停顿不得丢掉半字节的尾位";
}

// ---------------------------------------------------------------- .woz 弱位

/** 造一个最小的 WOZ1 文件：0 道只有开头 4 个 1 位，其余全 0（弱位区）。 */
std::vector<std::uint8_t> weakWoz() {
  std::vector<std::uint8_t> file;
  const auto append = [&file](std::initializer_list<std::uint8_t> bytes) { file.insert(file.end(), bytes); };
  append({'W', 'O', 'Z', '1', 0xFF, 0x0A, 0x0D, 0x0A, 0, 0, 0, 0});
  // INFO 块（60 字节）：盘片类型在偏移 1，1 是 5.25 英寸。
  append({'I', 'N', 'F', 'O', 60, 0, 0, 0});
  const std::size_t infoAt = file.size();
  file.insert(file.end(), 60, 0);
  file[infoAt + 1] = 1;
  // TMAP 块（160 字节）：只有第 0 项指向 0 号磁道。
  append({'T', 'M', 'A', 'P', 160, 0, 0, 0});
  const std::size_t mapAt = file.size();
  file.insert(file.end(), 160, 0xFF);
  file[mapAt] = 0;
  // TRKS 块：一个磁道记录 6656 字节，前 4 位是 1，位数 64 记在偏移 6648。
  append({'T', 'R', 'K', 'S', 0x00, 0x1A, 0, 0});
  const std::size_t trackAt = file.size();
  file.insert(file.end(), 6656, 0);
  file[trackAt] = 0xF0;
  file[trackAt + 6648] = 64;
  return file;
}

TEST(Disk2Lss, WozWeakBitsRandomizeAfterFourZeroBits) {
  MasterScheduler scheduler;
  StandardFloppyDrive drive;
  Disk2 disk(scheduler, 1.0, 1'000'000, d2::appleFormatOf);
  drive.insertImage(weakWoz(), false, "test.woz");
  disk.attachDrive(&drive);
  disk.reset(true);
  disk.read(MOTOR_ON);
  // 开头 4 个 1 位经窗口延迟一位输出：第 9 位收满 11110000。
  scheduler.advance(9);
  EXPECT_EQ(disk.read(Q6_LOW).value(), 0xF0);
  // 之后进入全 0 的弱位区：读头窗口全 0，输出约三成为 1 的随机位；
  // 锁存器不会像确定性全 0 盘那样永远停在 F0。
  bool leftF0 = false;
  for (int round = 0; round < 25 && !leftF0; ++round) {
    scheduler.advance(8);
    if (disk.read(Q6_LOW).value() != 0xF0) leftF0 = true;
  }
  EXPECT_TRUE(leftF0) << "弱位区应读出随机的位，不是恒定的值";
}

}  // namespace