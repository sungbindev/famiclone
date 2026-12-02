/*
 * ------------------------------------------------------------------------
 * 名称：ram-card.hpp
 * 说明：苹果类机型的 128K 内存卡（土星式）：8 个 16K 内存块，经槽的设备选择地址切块，
 *       读写方式与语言卡相同；出厂预装中西文 dBASE II 用的汉字库。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-03
 * 备注：设备选择地址 $C0n0-$C0nF（n 为 8 加槽号）：
 *       位 2 为 1 时（$C0n4-$C0n7、$C0nC-$C0nF）选内存块，
 *       块号 = 地址位 1..0 加地址位 3 左移一位；
 *       位 2 为 0 时与语言卡的 $C080-$C08B 相同：位 3 选 bank 2/bank 1，
 *       位 1..0 为 00、11 读卡上 RAM，01、10 读主板 ROM，奇数地址允许写、偶数地址禁止写。
 *       读 RAM 打开时卡驱动 $D000-$FFFF 的读，写允许打开时卡接收这段空间的写。
 *       内存块的布局与语言卡相同：bank 1 的 4K、bank 2 的 4K 与 $E000-$FFFF 的 8K。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ember::bootstrap {

/** 128K 内存卡；上电时预装汉字库。 */
class RamCard128 final {
 public:
  /** 一个内存块的大小。 */
  static constexpr std::size_t BLOCK_SIZE = 16 * 1024;
  /** 内存块数。 */
  static constexpr std::size_t BLOCK_COUNT = 8;
  /** 卡上全部内存的大小。 */
  static constexpr std::size_t MEMORY_SIZE = BLOCK_SIZE * BLOCK_COUNT;

  /** @param slot 槽号（1-7）。 */
  explicit RamCard128(unsigned slot);

  /** 上电：内存清零后装入预装的汉字库，并复位开关。 */
  void powerOn();

  /** 复位：开关回到读主板 ROM、禁止写、块 0、bank 2，内存内容保留。 */
  void reset();

  /** 偏移（$C000 起）是否是本卡的设备选择地址。 */
  [[nodiscard]] bool ownsRegister(std::uint8_t reg) const { return (reg & 0xF0U) == 0x80U + slot_ * 0x10U; }

  /** 访问本卡的设备选择地址（读写效果相同）。 */
  void access(std::uint8_t reg);

  /** 卡是否正在驱动 $D000-$FFFF 的读。 */
  [[nodiscard]] bool readsRam() const { return readRam_; }

  /** 卡是否接收 $D000-$FFFF 的写。 */
  [[nodiscard]] bool writesRam() const { return writeRam_; }

  /** 读 $D000-$FFFF 在当前块与 bank 下的内容。 */
  [[nodiscard]] std::uint8_t read(std::uint16_t address) const { return memory_[offset(address)]; }

  /** 写 $D000-$FFFF 在当前块与 bank 下的内容。 */
  void write(std::uint16_t address, std::uint8_t value) { memory_[offset(address)] = value; }

  /** 卡上全部内存，调试读写用。 */
  [[nodiscard]] std::vector<std::uint8_t>& memory() { return memory_; }
  [[nodiscard]] const std::vector<std::uint8_t>& memory() const { return memory_; }

  /** 当前选中的内存块（0-7）。 */
  [[nodiscard]] unsigned block() const { return block_; }

  /** $D000-$FFFF 的地址在当前块与 bank 下对应的卡上内存偏移。 */
  [[nodiscard]] std::size_t offset(std::uint16_t address) const;

 private:
  unsigned slot_;
  std::vector<std::uint8_t> memory_;
  unsigned block_{0};
  bool bank2_{true};
  bool readRam_{false};
  bool writeRam_{false};
};

}  // namespace ember::bootstrap
