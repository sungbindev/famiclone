/*
 * ------------------------------------------------------------------------
 * 名称：bung-machine-test.cpp
 * 说明：主机型号 bung（邦谷学习机）的测试：BIOS 大小、装载模式的地址译码与程序 RAM
 *       读写分组、存档 RAM、主板 RAM 与寄存器、离开装载模式后的窗口、系统模式的程序页、
 *       软盘游戏的接管与 MMC1、MMC3 接线、字符页宽度、名称表连接、外部锁存的记录、
 *       周期计数 IRQ、语音就绪位、盘片种类、鼠标报告、软复位、真实 BIOS 开机。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-01
 * 备注：真实 BIOS 在仓库的 ember/roms/bung_v1.0a.rom 与 bung_v1.5a.rom（32KB，纯 BIOS，
 *       没有文件头），文件不存在时跳过。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "../support/real-rom-support.hpp"
#include "bootstrap/machines/bung/bung.hpp"
#include "contracts/hardware/hardware-error.hpp"
#include "shared/errors/core-error.hpp"
#include "shared/hash/crc32.hpp"

namespace {

namespace hw = ember::contracts::hardware;
using ember::bootstrap::BungBoard;
using ember::bootstrap::BungMachine;

/** BIOS 4K 页的大小与页数。 */
constexpr std::size_t PAGE = 0x1000;
constexpr std::size_t PAGES = BungBoard::ROM_SIZE / PAGE;

/**
 * 合成的 BIOS：每个 4K 页的第一个字节是页号，其余是 NOP；复位向量指向 $F100，
 * 那里是一个把 $00 加 1 的死循环。
 */
std::vector<std::uint8_t> syntheticBios() {
  std::vector<std::uint8_t> bios(BungBoard::ROM_SIZE, 0xEA);
  for (std::size_t page = 0; page < PAGES; ++page) bios[page * PAGE] = static_cast<std::uint8_t>(page);
  const std::size_t lastPage = (PAGES - 1) * PAGE;
  const std::uint8_t loop[] = {0xE6, 0x00, 0x4C, 0x00, 0xF1};
  std::copy(std::begin(loop), std::end(loop), bios.begin() + static_cast<std::ptrdiff_t>(lastPage) + 0x100);
  bios[BungBoard::ROM_SIZE - 4] = 0x00;
  bios[BungBoard::ROM_SIZE - 3] = 0xF1;
  return bios;
}

std::uint8_t peek(BungMachine& machine, std::uint16_t address) { return machine.peekCpuBus(address); }

/** 经真实的总线写 CPU 地址（与 CPU 写一样有副作用）。 */
void poke(BungMachine& machine, std::uint16_t address, std::uint8_t value) {
  const std::uint8_t bytes[] = {value};
  machine.debugger()->writeMemory("cpu", address, bytes);
}

void pokeVideo(BungMachine& machine, std::uint16_t address, std::uint8_t value) {
  const std::uint8_t bytes[] = {value};
  machine.debugger()->writeMemory("ppu", address, bytes);
}

std::uint8_t peekVideo(BungMachine& machine, std::uint16_t address) {
  std::uint8_t value = 0;
  machine.debugger()->readMemory("ppu", address, std::span<std::uint8_t>(&value, 1));
  return value;
}

/** 通电后的合成机器。 */
struct Rig {
  Rig() : machine(syntheticBios()) { machine.powerOn(); }
  BungMachine machine;
};

/** 往程序 RAM 里每个 8K 页的第一个字节放标记（页号加 base）。 */
void markProgramPages(BungMachine& machine, unsigned pages, std::uint8_t base) {
  for (unsigned bank = 0; bank < pages; ++bank) machine.board().programRam()[bank * 0x2000] = static_cast<std::uint8_t>(base + bank);
}

/** 往字符 RAM 里每个 1K 页的第一个字节放标记（页号加 base）。 */
void markCharacterPages(BungMachine& machine, unsigned pages, std::uint8_t base) {
  for (unsigned bank = 0; bank < pages; ++bank) machine.board().characterRam()[bank * 0x400] = static_cast<std::uint8_t>(base + bank);
}

/** 软盘游戏的装载程序在内部 RAM 里留下的标记。 */
void markDiskGame(BungMachine& machine) {
  const std::uint8_t mark[] = {'F', 'C', ' ', 'G', 'A', 'M', 'E', 'S'};
  machine.debugger()->writeMemory("board.ram", 0x600, mark);
}

/**
 * 让一个软盘游戏接管机器：程序 RAM 的 16 页放标记 0x20 起，程序页号掩码为 3（16 个 8K 页），
 * 机器模式 mode，最后用 handover 写 $42FF 交出机器。
 */
void startDiskGame(BungMachine& machine, unsigned mode, std::uint8_t handover) {
  markProgramPages(machine, 16, 0x20);
  markDiskGame(machine);
  poke(machine, 0x4183, 0x30);
  poke(machine, 0x4181, static_cast<std::uint8_t>(mode << 4));
  poke(machine, 0x42FF, handover);
}

/** 把一段数据最后 4 个字节改成合适的值，让整段的 CRC-32 等于 target。 */
void forgeCrc32Tail(std::span<std::uint8_t> data, std::uint32_t target) {
  const std::size_t head = data.size() - 4;
  const auto& table = ember::shared::detail::CRC32_TABLE;
  const std::uint32_t start = ~ember::shared::crc32(std::span<const std::uint8_t>(data.data(), head));
  std::uint32_t want = ~target;
  unsigned index[4] = {};
  for (int step = 3; step >= 0; --step) {
    unsigned found = 0;
    while ((table[found] >> 24) != (want >> 24)) ++found;
    index[step] = found;
    want = (want ^ table[found]) << 8;
  }
  std::uint32_t state = start;
  for (unsigned step = 0; step < 4; ++step) {
    data[head + step] = static_cast<std::uint8_t>((state ^ index[step]) & 0xFFU);
    state = table[index[step]] ^ (state >> 8);
  }
}

/** 往机器送一个鼠标位移与按键状态。 */
void moveMouse(BungMachine& machine, double dx, double dy, std::uint8_t buttons) {
  hw::MouseInput mouse;
  mouse.kind = hw::MouseKind::Move;
  mouse.dx = dx;
  mouse.dy = dy;
  mouse.buttons = buttons;
  machine.input(mouse);
}

/** MMC1 的串行写入：五次写入之间隔几个 CPU 周期，免得被当成同一次读改写。 */
void writeMmc1(BungMachine& machine, std::uint16_t address, std::uint8_t value) {
  for (int bit = 0; bit < 5; ++bit) {
    poke(machine, address, static_cast<std::uint8_t>((value >> bit) & 1U));
    machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 4);
  }
}

TEST(BungMachine, RejectsABiosOfTheWrongSize) {
  try {
    BungMachine machine(std::vector<std::uint8_t>(BungBoard::ROM_SIZE / 2, 0));
    FAIL() << "应该抛出异常";
  } catch (const ember::shared::CoreError& error) {
    EXPECT_EQ(error.code(), hw::ERROR_INVALID_ARGUMENT);
  }
}

// ---------------------------------------------------------------- 装载模式

TEST(BungMachine, LoadModeShowsTheBiosPageNamedByTheRegisterAtE000AndTheLastPageAtF000) {
  Rig rig;
  EXPECT_EQ(peek(rig.machine, 0xE000), 0) << "上电后 $4180 为 0：$E000 是第 0 页";
  EXPECT_EQ(peek(rig.machine, 0xF000), PAGES - 1);
  poke(rig.machine, 0x4180, 0x03);
  EXPECT_EQ(peek(rig.machine, 0xE000), 3);
  EXPECT_EQ(peek(rig.machine, 0xF000), PAGES - 1) << "$F000 一直是最后一页";
  poke(rig.machine, 0x4180, 0x83);
  EXPECT_EQ(peek(rig.machine, 0xE000), 3) << "位 7 是存档 RAM 的开关，不影响 BIOS 页";
}

TEST(BungMachine, OnlyBiosGroupZeroHasContent) {
  Rig rig;
  poke(rig.machine, 0x41AF, 0x01);
  EXPECT_EQ(peek(rig.machine, 0xF000), 0) << "第 1 组没有内容，读出 0";
  EXPECT_EQ(peek(rig.machine, 0xE000), 0);
  poke(rig.machine, 0x41AF, 0x00);
  EXPECT_EQ(peek(rig.machine, 0xF000), PAGES - 1);
}

TEST(BungMachine, ProgramRamHasSeparateReadAndWriteGroupsAndSixThousandIsTheGroupsTail) {
  Rig rig;
  poke(rig.machine, 0x4190, 2);
  poke(rig.machine, 0x4191, 5);
  poke(rig.machine, 0x8000, 0xAA);
  poke(rig.machine, 0x6000, 0xBB);
  EXPECT_EQ(rig.machine.board().programRam()[5 * 0x8000], 0xAA) << "写入落在写组";
  EXPECT_EQ(rig.machine.board().programRam()[5 * 0x8000 + 0x6000], 0xBB) << "$6000 是写组的后 8K";
  EXPECT_EQ(peek(rig.machine, 0x8000), 0) << "读组还是第 2 组";
  poke(rig.machine, 0x4190, 5);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0xAA);
  EXPECT_EQ(peek(rig.machine, 0x6000), 0xBB);
  poke(rig.machine, 0xE000, 0x11);
  EXPECT_NE(peek(rig.machine, 0xE000), 0x11) << "$E000 以上是 ROM，写入忽略";
}

TEST(BungMachine, TheSaveRamWindowReplacesSixThousandWhileBitSevenOfTheBiosRegisterIsSet) {
  Rig rig;
  poke(rig.machine, 0x4191, 1);
  poke(rig.machine, 0x6000, 0x11);
  poke(rig.machine, 0x4180, 0x80);
  poke(rig.machine, 0x6000, 0x22);
  EXPECT_EQ(peek(rig.machine, 0x6000), 0x22);
  EXPECT_EQ(rig.machine.board().saveRam()[0], 0x22);
  EXPECT_EQ(rig.machine.board().programRam()[0x8000 + 0x6000], 0x11) << "之前写进程序 RAM 的不受影响";
  poke(rig.machine, 0x41AF, 0x01);
  EXPECT_EQ(peek(rig.machine, 0x6000), 0) << "$41AF 位 1-0 选存档 RAM 的 8K 页";
  poke(rig.machine, 0x6000, 0x33);
  EXPECT_EQ(rig.machine.board().saveRam()[0x2000], 0x33);
}

TEST(BungMachine, BoardRamKeepsWhatIsWrittenToAddressesTheRegistersDoNotHandle) {
  Rig rig;
  poke(rig.machine, 0x4200, 0x5A);
  poke(rig.machine, 0x5FFF, 0xA5);
  EXPECT_EQ(peek(rig.machine, 0x4200), 0x5A);
  EXPECT_EQ(peek(rig.machine, 0x5FFF), 0xA5);
  EXPECT_EQ(rig.machine.board().boardRam()[0x0200], 0x5A);
  EXPECT_EQ(rig.machine.board().boardRam()[0x1FFF], 0xA5);
}

TEST(BungMachine, RegistersKeepTheirValueAndOnlySomeReadBack) {
  Rig rig;
  poke(rig.machine, 0x4192, 0x77);
  EXPECT_EQ(rig.machine.board().registers()[0x12], 0x77);
  EXPECT_EQ(peek(rig.machine, 0x4192), 0x77) << "没有专门处理的寄存器写入同时落在主板 RAM 里";
  poke(rig.machine, 0x4182, 0x20);
  EXPECT_EQ(rig.machine.board().registers()[0x02], 0x20);
  EXPECT_EQ(peek(rig.machine, 0x4182), 0) << "$4182 有专门的处理，不落在主板 RAM";
  poke(rig.machine, 0x41AE, 0x6C);
  EXPECT_EQ(peek(rig.machine, 0x41AE), 0x6C);
  poke(rig.machine, 0x41AF, 0x02);
  EXPECT_EQ(peek(rig.machine, 0x41AF), 0x02);
}

// ---------------------------------------------------------------- 离开装载模式

TEST(BungMachine, WritingA42FcLeavesLoadModeAndTheBiosFillsTheWholeWindow) {
  Rig rig;
  EXPECT_TRUE(rig.machine.board().loadMode());
  poke(rig.machine, 0x42FC, 0);
  EXPECT_FALSE(rig.machine.board().loadMode());
  for (std::size_t page = 0; page < PAGES; ++page) EXPECT_EQ(peek(rig.machine, static_cast<std::uint16_t>(0x8000 + page * PAGE)), page);
  EXPECT_EQ(peek(rig.machine, 0x6000), 0) << "$6000 是存档 RAM";
  poke(rig.machine, 0x6000, 0x42);
  EXPECT_EQ(peek(rig.machine, 0x6000), 0x42);
  poke(rig.machine, 0x8000, 0x99);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0) << "ROM 不可写";
}

TEST(BungMachine, SystemModeMapsTheWindowOntoProgramRamPagesByTheWidthField) {
  Rig rig;
  markProgramPages(rig.machine, 64, 0x40);
  poke(rig.machine, 0x4183, 0xFF);
  poke(rig.machine, 0x4190, 5);
  poke(rig.machine, 0x4191, 6);
  poke(rig.machine, 0x4192, 7);
  poke(rig.machine, 0x4193, 8);
  poke(rig.machine, 0x4181, 0x10);
  poke(rig.machine, 0x42FC, 0);
  // 8K 页：四个窗口各用一个页寄存器。
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x45);
  EXPECT_EQ(peek(rig.machine, 0xA000), 0x46);
  EXPECT_EQ(peek(rig.machine, 0xC000), 0x47);
  EXPECT_EQ(peek(rig.machine, 0xE000), 0x48);
  // 16K 页：$4190 与 $4192 各管 16K。
  poke(rig.machine, 0x4190, 2);
  poke(rig.machine, 0x4192, 3);
  poke(rig.machine, 0x4181, 0x14);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x44);
  EXPECT_EQ(peek(rig.machine, 0xA000), 0x45);
  EXPECT_EQ(peek(rig.machine, 0xC000), 0x46);
  EXPECT_EQ(peek(rig.machine, 0xE000), 0x47);
  // 32K 页：只用 $4190。
  poke(rig.machine, 0x4190, 1);
  poke(rig.machine, 0x4181, 0x18);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x44);
  EXPECT_EQ(peek(rig.machine, 0xE000), 0x47);
}

TEST(BungMachine, TheProgramPageMaskCutsTheSystemPageNumbers) {
  Rig rig;
  markProgramPages(rig.machine, 64, 0x40);
  poke(rig.machine, 0x4183, 0x10);
  poke(rig.machine, 0x4190, 0x0D);
  poke(rig.machine, 0x4181, 0x10);
  poke(rig.machine, 0x42FC, 0);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x45) << "掩码为 1 时 8K 页号只留低 3 位：13 变成 5";
}

TEST(BungMachine, SystemModeWritesGoToProgramRam) {
  Rig rig;
  poke(rig.machine, 0x4183, 0xFF);
  poke(rig.machine, 0x4190, 3);
  poke(rig.machine, 0x4181, 0x10);
  poke(rig.machine, 0x42FC, 0);
  poke(rig.machine, 0x8123, 0x5C);
  EXPECT_EQ(rig.machine.board().programRam()[3 * 0x2000 + 0x123], 0x5C);
  EXPECT_EQ(peek(rig.machine, 0x8123), 0x5C);
}

// ---------------------------------------------------------------- 软盘游戏

TEST(BungMachine, HandingOverADiskGameCopiesTheProgramAndItsBankWritesBankTheProgram) {
  Rig rig;
  BungBoard& board = rig.machine.board();
  startDiskGame(rig.machine, 0, 0x00);
  EXPECT_TRUE(board.diskGame());
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x20);
  EXPECT_EQ(peek(rig.machine, 0xC000), 0x2E) << "高半固定在最后 16K";
  EXPECT_EQ(board.gameRam()[0x2000], 0x21) << "程序 RAM 复制进了游戏程序 RAM";
  // 交接值的位 7-5 为 0 时按程序页数定模式：16 页是模式 2，写入换低半 16K。
  poke(rig.machine, 0x8000, 0x03);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x26) << "写 $8000 选第 3 个 16K（8K 页 6）";
  EXPECT_EQ(peek(rig.machine, 0xA000), 0x27);
  EXPECT_EQ(peek(rig.machine, 0xC000), 0x2E);
}

TEST(BungMachine, TheGameModeFieldOfTheHandoverValueSelectsTheBankingStyle) {
  Rig rig;
  startDiskGame(rig.machine, 0, 0x80);
  poke(rig.machine, 0x8000, 0x03);
  EXPECT_EQ(peek(rig.machine, 0xC000), 0x22) << "模式 4：位 7-5 为 4，写入的位 6-4 选 32K 组，第 0 组的 $C000 是 8K 页 2";
  poke(rig.machine, 0x8000, 0x10);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x24) << "第 1 个 32K 是 8K 页 4-7";
}

TEST(BungMachine, ADiskGameWhoseProgramHasTheKnownChecksumUsesHorizontalMirroring) {
  const auto programWithChecksum = [](bool known) {
    Rig rig;
    markProgramPages(rig.machine, 16, 0x20);
    if (known) {
      auto& ram = rig.machine.board().programRam();
      forgeCrc32Tail(std::span<std::uint8_t>(ram.data(), 16 * 0x2000), 0x0B6DB15DU);
      EXPECT_EQ(ember::shared::crc32(std::span<const std::uint8_t>(ram.data(), 16 * 0x2000)), 0x0B6DB15DU);
    }
    markDiskGame(rig.machine);
    poke(rig.machine, 0x4183, 0x30);
    poke(rig.machine, 0x4181, 0x00);
    poke(rig.machine, 0x42FF, 0x00);
    pokeVideo(rig.machine, 0x2000, 0x11);
    return std::pair{peekVideo(rig.machine, 0x2400), peekVideo(rig.machine, 0x2800)};
  };
  EXPECT_EQ(programWithChecksum(true), (std::pair<std::uint8_t, std::uint8_t>{0x11, 0})) << "横向镜像：$2400 与 $2000 同页";
  EXPECT_EQ(programWithChecksum(false), (std::pair<std::uint8_t, std::uint8_t>{0, 0x11})) << "其他游戏按交接值的位 4 取垂直镜像";
}

TEST(BungMachine, AnAddressLoadedIntoTheNametableSelectsTheBootScreenCharacterPage) {
  Rig rig;
  markCharacterPages(rig.machine, 512, 0);
  poke(rig.machine, 0x42FC, 0);
  poke(rig.machine, 0x4194, 0x41);
  poke(rig.machine, 0x2006, 0x23);
  poke(rig.machine, 0x2006, 0x00);
  EXPECT_EQ(peekVideo(rig.machine, 0x1000), static_cast<std::uint8_t>((0x41 + 3 - 2) * 4)) << "名称表地址的位 9-8 为 3：第 3 行组";
  poke(rig.machine, 0x2006, 0x21);
  poke(rig.machine, 0x2006, 0x00);
  EXPECT_EQ(peekVideo(rig.machine, 0x1000), static_cast<std::uint8_t>((0x41 + 1 - 2) * 4));
  poke(rig.machine, 0x2006, 0x10);
  poke(rig.machine, 0x2006, 0x00);
  EXPECT_EQ(peekVideo(rig.machine, 0x1000), static_cast<std::uint8_t>((0x41 + 1 - 2) * 4)) << "地址不在名称表里不换页";
}

TEST(BungMachine, ADiskGameSwitchesToNtscWhenItStartsAndAHardResetGoesBackToDendy) {
  const auto frameTicks = [](Rig& rig) {
    const auto before = rig.machine.clock().now();
    rig.machine.runFrame();
    return rig.machine.clock().now() - before;
  };
  Rig rig;
  EXPECT_FALSE(rig.machine.ntsc());
  EXPECT_NEAR(rig.machine.framesPerSecond(), 50.0, 0.01);
  std::fill(rig.machine.board().programRam().begin(), rig.machine.board().programRam().end(), std::uint8_t{0xEA});
  markDiskGame(rig.machine);
  poke(rig.machine, 0x4183, 0x30);
  poke(rig.machine, 0x4181, 0x00);
  poke(rig.machine, 0x42FF, 0x00);
  ASSERT_TRUE(rig.machine.board().diskGame());
  EXPECT_FALSE(rig.machine.ntsc()) << "要等下一个帧时钟";
  for (int frame = 0; frame < 3; ++frame) rig.machine.runFrame();
  EXPECT_TRUE(rig.machine.ntsc());
  EXPECT_NEAR(rig.machine.framesPerSecond(), 60.0988, 0.001);
  EXPECT_NEAR(static_cast<double>(frameTicks(rig)), 262.0 * 341.0 * 5.0, 200.0);
  rig.machine.powerOn();
  EXPECT_FALSE(rig.machine.ntsc());
  EXPECT_NEAR(rig.machine.framesPerSecond(), 50.0, 0.01);
  for (int frame = 0; frame < 2; ++frame) rig.machine.runFrame();
  EXPECT_NEAR(static_cast<double>(frameTicks(rig)), 312.0 * 341.0 * 5.0, 200.0);
}

TEST(BungMachine, AnOwnGameDiskKeepsTheDendyTiming) {
  Rig rig;
  std::fill(rig.machine.board().programRam().begin(), rig.machine.board().programRam().end(), std::uint8_t{0xEA});
  markDiskGame(rig.machine);
  poke(rig.machine, 0x4183, 0x30);
  poke(rig.machine, 0x4181, 0x40);
  poke(rig.machine, 0x42FF, 0x00);
  for (int frame = 0; frame < 3; ++frame) rig.machine.runFrame();
  EXPECT_FALSE(rig.machine.ntsc());
}

TEST(BungMachine, AFirstHandoverWithoutTheDiskGameMarkIsNotADiskGame) {
  Rig rig;
  markProgramPages(rig.machine, 16, 0x20);
  poke(rig.machine, 0x42FC, 0x00);
  EXPECT_FALSE(rig.machine.board().diskGame());
  EXPECT_EQ(peek(rig.machine, 0xA000), 2) << "窗口仍是 BIOS 的页";
}

TEST(BungMachine, MmcOneGamesSelectProgramPagesThroughTheShiftRegister) {
  Rig rig;
  startDiskGame(rig.machine, 2, 0x00);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x20);
  EXPECT_EQ(peek(rig.machine, 0xC000), 0x2E);
  writeMmc1(rig.machine, 0xE000, 3);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x26) << "第 3 个 16K";
  EXPECT_EQ(peek(rig.machine, 0xA000), 0x27);
  EXPECT_EQ(peek(rig.machine, 0xC000), 0x2E) << "$C000 固定最后 16K";
}

TEST(BungMachine, MmcThreeGamesSelectEightKilobytePagesAndKeepTheLastTwoFixed) {
  Rig rig;
  startDiskGame(rig.machine, 3, 0x00);
  poke(rig.machine, 0x8000, 6);
  poke(rig.machine, 0x8001, 5);
  poke(rig.machine, 0x8000, 7);
  poke(rig.machine, 0x8001, 9);
  EXPECT_EQ(peek(rig.machine, 0x8000), 0x25);
  EXPECT_EQ(peek(rig.machine, 0xA000), 0x29);
  EXPECT_EQ(peek(rig.machine, 0xC000), 0x2E) << "倒数第二页按游戏的页数取";
  EXPECT_EQ(peek(rig.machine, 0xE000), 0x2F);
}

// ---------------------------------------------------------------- 字符页与名称表

TEST(BungMachine, InLoadModeAnyCharacterRegisterSelectsAnEightKilobytePage) {
  Rig rig;
  markCharacterPages(rig.machine, 64, 0x10);
  poke(rig.machine, 0x4198, 2);
  EXPECT_EQ(peekVideo(rig.machine, 0x0000), 0x10 + 16);
  poke(rig.machine, 0x419C, 0x42);
  EXPECT_EQ(peekVideo(rig.machine, 0x0000), 0x10 + 16) << "只有 $4198 的值有用，且只取低 6 位";
}

TEST(BungMachine, TheCharacterPageWidthFieldDecidesWhichRegistersMapWhichWindows) {
  Rig rig;
  markCharacterPages(rig.machine, 128, 0x10);
  poke(rig.machine, 0x42FC, 0);
  // 1K 页：每个寄存器管一个 1K 窗口。
  poke(rig.machine, 0x4181, 0x00);
  poke(rig.machine, 0x419B, 5);
  EXPECT_EQ(peekVideo(rig.machine, 0x0C00), 0x10 + 5);
  // 2K 页：偶数寄存器管 2K。
  poke(rig.machine, 0x4181, 0x01);
  poke(rig.machine, 0x419A, 3);
  EXPECT_EQ(peekVideo(rig.machine, 0x0800), 0x10 + 6);
  EXPECT_EQ(peekVideo(rig.machine, 0x0C00), 0x10 + 7);
  // 4K 页：每 4 个寄存器管 4K。
  poke(rig.machine, 0x4181, 0x02);
  poke(rig.machine, 0x419C, 2);
  EXPECT_EQ(peekVideo(rig.machine, 0x1000), 0x10 + 8);
  EXPECT_EQ(peekVideo(rig.machine, 0x1C00), 0x10 + 11);
  // 8K 页：只用 $4198。
  poke(rig.machine, 0x4181, 0x03);
  poke(rig.machine, 0x4198, 1);
  EXPECT_EQ(peekVideo(rig.machine, 0x0000), 0x10 + 8);
  EXPECT_EQ(peekVideo(rig.machine, 0x1C00), 0x10 + 15);
}

TEST(BungMachine, TheMirrorTypeFieldOfTheCounterRegisterConnectsTheNametables) {
  Rig rig;
  poke(rig.machine, 0x4182, 0x20);
  pokeVideo(rig.machine, 0x2000, 0x11);
  pokeVideo(rig.machine, 0x2400, 0x22);
  EXPECT_EQ(peekVideo(rig.machine, 0x2800), 0x11) << "类型 2：垂直镜像";
  EXPECT_EQ(peekVideo(rig.machine, 0x2C00), 0x22);
  poke(rig.machine, 0x4182, 0x30);
  EXPECT_EQ(peekVideo(rig.machine, 0x2400), 0x11) << "类型 3：水平镜像";
  poke(rig.machine, 0x4182, 0x00);
  EXPECT_EQ(peekVideo(rig.machine, 0x2C00), peekVideo(rig.machine, 0x2000)) << "类型 0：四个名称表都用第 0 页";
  poke(rig.machine, 0x4182, 0x10);
  pokeVideo(rig.machine, 0x2000, 0x33);
  EXPECT_EQ(peekVideo(rig.machine, 0x2C00), 0x33) << "类型 1：四个名称表都用第 1 页";
}

TEST(BungMachine, WritingTheNametableRecordsTheCharacterPageForTheExternalLatch) {
  Rig rig;
  poke(rig.machine, 0x418D, 0x02);
  poke(rig.machine, 0x4194, 0x33);
  pokeVideo(rig.machine, 0x2005, 0x41);
  pokeVideo(rig.machine, 0x2405, 0x42);
  EXPECT_EQ(rig.machine.board().tileBanks()[0x005], 0x33);
  EXPECT_EQ(rig.machine.board().tileBanks()[0x405], 0x33);
  poke(rig.machine, 0x4194, 0x44);
  pokeVideo(rig.machine, 0x2005, 0x43);
  EXPECT_EQ(rig.machine.board().tileBanks()[0x005], 0x44);
  poke(rig.machine, 0x418D, 0x00);
  poke(rig.machine, 0x4194, 0x55);
  pokeVideo(rig.machine, 0x2005, 0x44);
  EXPECT_EQ(rig.machine.board().tileBanks()[0x005], 0x44) << "位 1 为 0 时不记录";
}

// ---------------------------------------------------------------- 周期计数 IRQ

TEST(BungMachine, TheCounterRunsUpFromTheLoadedValueAndRaisesAnIrqAtTheTop) {
  Rig rig;
  poke(rig.machine, 0x4182, 0x02);
  poke(rig.machine, 0x41A1, 0xF0);
  poke(rig.machine, 0x41A2, 0xFF);
  EXPECT_EQ(rig.machine.board().counterValue(), 0xFFF0);
  EXPECT_EQ(peek(rig.machine, 0x41A1), 0xF0);
  EXPECT_EQ(peek(rig.machine, 0x41A2), 0xFF);
  rig.machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 100);
  EXPECT_EQ(rig.machine.board().counterValue(), 0xFFF0) << "没有允许时不走";
  EXPECT_FALSE(rig.machine.board().counterIrqPending());
  poke(rig.machine, 0x41A3, 0x01);
  rig.machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 100);
  EXPECT_TRUE(rig.machine.board().counterIrqPending());
  EXPECT_EQ(rig.machine.board().counterValue(), 0xFFFF);
  poke(rig.machine, 0x41A3, 0x00);
  EXPECT_FALSE(rig.machine.board().counterIrqPending()) << "写 $41A3 撤销请求";
}

TEST(BungMachine, TheCounterRunsDownToZeroInModeThree) {
  Rig rig;
  poke(rig.machine, 0x4182, 0x03);
  poke(rig.machine, 0x41A1, 0x05);
  poke(rig.machine, 0x41A2, 0x00);
  poke(rig.machine, 0x41A3, 0x01);
  EXPECT_EQ(rig.machine.board().counterValue(), 5);
  rig.machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 100);
  EXPECT_TRUE(rig.machine.board().counterIrqPending());
  EXPECT_EQ(rig.machine.board().counterValue(), 0);
}

TEST(BungMachine, TheCounterDoesNotRunInTheOtherModes) {
  Rig rig;
  poke(rig.machine, 0x4182, 0x01);
  poke(rig.machine, 0x41A1, 0x05);
  poke(rig.machine, 0x41A3, 0x01);
  rig.machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 100);
  EXPECT_FALSE(rig.machine.board().counterIrqPending());
  EXPECT_EQ(rig.machine.board().counterValue(), 5);
}

// ---------------------------------------------------------------- 语音与盘片

TEST(BungMachine, TheSpeechChipIsReadyAfterItsStartupWaitAndANonNibbleWriteResetsIt) {
  Rig rig;
  EXPECT_EQ(peek(rig.machine, 0x41AC), 0) << "复位后要等一阵才就绪";
  for (int frame = 0; frame < 3; ++frame) rig.machine.runFrame();
  EXPECT_EQ(peek(rig.machine, 0x41AC), 0x40);
  poke(rig.machine, 0x41AC, 0x51);
  poke(rig.machine, 0x41AC, 0x52);
  EXPECT_EQ(peek(rig.machine, 0x41AC), 0x40);
  poke(rig.machine, 0x41AC, 0x00);
  EXPECT_EQ(peek(rig.machine, 0x41AC), 0) << "写入高半字节不是 5 就复位语音芯片";
}

TEST(BungMachine, TheDiskTypeIsRecognizedFromTheImageContentOnceTheFirstFrameHasPassed) {
  struct Case {
    std::vector<const char*> texts;
    std::uint8_t type;
  };
  const Case cases[] = {{{"FCEC_CE"}, 1}, {{"SMDOS", "MCCDOS"}, 2}, {{"JR_WINFD", "BUNGWINS"}, 3}, {{"SMDOS"}, 0}};
  for (const Case& item : cases) {
    Rig rig;
    std::vector<std::uint8_t> image(1474560, 0);
    std::size_t offset = 0x2600;
    for (const char* text : item.texts) {
      std::copy(text, text + std::char_traits<char>::length(text), image.begin() + static_cast<std::ptrdiff_t>(offset));
      offset += 0x40;
    }
    rig.machine.floppyDrive(0)->insertImage(std::move(image), false, "disk.img");
    EXPECT_EQ(peek(rig.machine, 0x41AF) & 0x01, 0) << "第一帧之前还没有记下盘片";
    rig.machine.runFrame();
    EXPECT_EQ(rig.machine.board().diskType(), item.type) << item.texts.front();
    EXPECT_EQ(peek(rig.machine, 0x41AF) & 0x01, 0x01);
    EXPECT_EQ(peek(rig.machine, 0x41AB) & 0x10, 0x10);
  }
}

TEST(BungMachine, ADiskAlreadyInTheDriveAtPowerOnIsRecognizedAtOnce) {
  BungMachine machine(syntheticBios());
  std::vector<std::uint8_t> image(1474560, 0);
  const char text[] = "FCEC_CE";
  std::copy(text, text + 7, image.begin() + 0x2600);
  machine.floppyDrive(0)->insertImage(std::move(image), false, "disk.img");
  machine.powerOn();
  EXPECT_EQ(machine.board().diskType(), 1);
}

// ---------------------------------------------------------------- 鼠标

TEST(BungMachine, TheMouseReportIsDepositedAtFfabEveryFrameInSystemMode) {
  Rig rig;
  poke(rig.machine, 0x4183, 0xFF);
  for (unsigned reg = 0; reg < 4; ++reg) poke(rig.machine, static_cast<std::uint16_t>(0x4190 + reg), static_cast<std::uint8_t>(reg));
  poke(rig.machine, 0x4181, 0x10);
  poke(rig.machine, 0x42FC, 0);
  moveMouse(rig.machine, 3, -2, 1);
  rig.machine.runFrame();
  EXPECT_EQ(peek(rig.machine, 0xFFAB), 0xC0 | 0x20 | 0x0C) << "左键按下；纵向 -2 的位 7、6 为 1、1，放在位 3、2";
  EXPECT_EQ(peek(rig.machine, 0xFFAC), 0x83);
  EXPECT_EQ(peek(rig.machine, 0xFFAD), 0xBE);
  rig.machine.runFrame();
  EXPECT_EQ(peek(rig.machine, 0xFFAB), 0xC0 | 0x20) << "位移每帧取走一次，下一帧没有位移，按键还按着";
  EXPECT_EQ(peek(rig.machine, 0xFFAC), 0x80);
  EXPECT_EQ(peek(rig.machine, 0xFFAD), 0x80);
}

TEST(BungMachine, TheMouseReportIsNotDepositedOutsideSystemMode) {
  Rig rig;
  poke(rig.machine, 0x42FC, 0);
  moveMouse(rig.machine, 3, 0, 1);
  for (int frame = 0; frame < 3; ++frame) rig.machine.runFrame();
  EXPECT_EQ(rig.machine.board().programRam()[0x1FAB], 0);
  EXPECT_EQ(rig.machine.board().programRam()[0x1FAC], 0);
}

// ---------------------------------------------------------------- 外设与电源

TEST(BungMachine, APollOfTheIdleKeyboardFindsTheClockLowRightAfterTheHostLetsGo) {
  Rig rig;
  poke(rig.machine, 0x418E, 0x01);
  rig.machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 4);
  poke(rig.machine, 0x418E, 0x03);
  EXPECT_EQ(peek(rig.machine, 0x418E) & 0x03, 0x01) << "时钟线还没有升回高，数据线是高";
  rig.machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 200);
  EXPECT_EQ(peek(rig.machine, 0x418E) & 0x03, 0x03);
}

TEST(BungMachine, ACommandByteWrittenWhileTheDorHoldsTheFloppyControllerInResetReleasesTheReset) {
  Rig rig;
  poke(rig.machine, 0x418B, 0x1C);
  poke(rig.machine, 0x418B, 0x00);
  EXPECT_EQ(peek(rig.machine, 0x418B) & 0x04, 0) << "写数据寄存器之前复位还是着的";
  EXPECT_EQ(peek(rig.machine, 0x4188) & 0x80, 0x80);
  poke(rig.machine, 0x4189, 0x0F);
  EXPECT_EQ(peek(rig.machine, 0x418B) & 0x04, 0x04);
  rig.machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 400);
  EXPECT_EQ(peek(rig.machine, 0x4188) & 0xC0, 0x80) << "第一个命令字节已被取走，控制器等着第二个参数字节";
  poke(rig.machine, 0x4189, 0x00);
  rig.machine.run(BungMachine::CPU_TICKS_PER_CYCLE * 400);
  EXPECT_EQ(peek(rig.machine, 0x4188) & 0x80, 0x80);
}

TEST(BungMachine, FloppyDriveKeyboardAndMouseBelongToTheMachine) {
  Rig rig;
  EXPECT_NE(rig.machine.floppyDrive(0), nullptr);
  EXPECT_EQ(rig.machine.floppyDrive(1), nullptr);
  EXPECT_TRUE(rig.machine.keyboardIsMachineInput());
  EXPECT_TRUE(rig.machine.hasMouse());
  EXPECT_EQ(rig.machine.padPortCount(), 1U);
  EXPECT_THROW(rig.machine.setButtons(1, 0), ember::shared::CoreError);
}

TEST(BungMachine, APressedKeyReachesTheKeyboardInterfaceAndRaisesItsRequest) {
  Rig rig;
  rig.machine.input(hw::KeyInput{"KeyA", true});
  rig.machine.runFrame();
  EXPECT_TRUE(rig.machine.keyboard().requesting());
}

TEST(BungMachine, PowerOnRunsTheProgramFromTheResetVectorAndASoftResetKeepsTheRegisters) {
  Rig rig;
  rig.machine.runFrame();
  rig.machine.runFrame();
  EXPECT_NE(peek(rig.machine, 0x00), 0) << "程序在运行";
  poke(rig.machine, 0x4180, 0x05);
  poke(rig.machine, 0x4190, 0x03);
  rig.machine.softReset();
  EXPECT_EQ(rig.machine.board().registers()[0x00], 0x05) << "软复位不动主板";
  EXPECT_EQ(rig.machine.board().registers()[0x10], 0x03);
  rig.machine.runFrame();
  EXPECT_TRUE(rig.machine.isPoweredOn());
  rig.machine.powerOff();
  rig.machine.powerOn();
  EXPECT_EQ(rig.machine.board().registers()[0x00], 0) << "上电清零寄存器";
  EXPECT_EQ(rig.machine.board().registers()[0x03], 0xFF);
  EXPECT_TRUE(rig.machine.board().loadMode());
}

TEST(BungMachine, TheFrameRateIsFiftyHertz) {
  Rig rig;
  EXPECT_NEAR(rig.machine.framesPerSecond(), 50.0, 0.1);
}

// ---------------------------------------------------------------- 真实 BIOS

void bootRealBios(const char* file) {
  std::vector<std::uint8_t> bios = ember::test::readMachineRom(file);
  if (bios.empty()) GTEST_SKIP() << std::string("没有找到 ember/roms/") + file;
  BungMachine machine(std::move(bios));
  machine.powerOn();
  for (int frame = 0; frame < 200; ++frame) machine.runFrame();
  const hw::FrameBuffer picture = machine.frame();
  ASSERT_EQ(picture.width, 256U);
  ASSERT_EQ(picture.height, 240U);
  const std::set<std::uint32_t> colors(picture.pixels.begin(), picture.pixels.end());
  EXPECT_GT(colors.size(), 1U) << "BIOS 开机后画面不应该是纯色";
}

TEST(BungMachineRealBios, BootsVersionOneZeroA) { bootRealBios("bung_v1.0a.rom"); }

TEST(BungMachineRealBios, BootsVersionOneFiveA) { bootRealBios("bung_v1.5a.rom"); }

}  // namespace
