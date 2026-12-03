/*
 * ------------------------------------------------------------------------
 * 名称：nametable-pattern.hpp
 * 说明：“背景图案表跟随名称表”电路（实现 MapperCircuit 契约）：背景图块取图案时，按这个图块所在的名称表决定读图案表 0（$0000 起）还是图案表 1（$1000 起）；不含存储。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：写寄存器（任意地址）：位 n（0 到 3）为 1 表示取自名称表 n 的背景图块读图案表 1，其他读图案表 $2000 位 4 选的那张；
 *       背景图块的取指顺序是名称表字节、属性字节、图案低位平面、图案高位平面，电路据此认出“紧跟在属性字节之后的两次图案表读取”是背景的，精灵的读取之前没有属性字节，不改写；
 *       不影响精灵与 CPU 对显存的访问；电路不挂总线，由使用它的卡带在 PPU 每次读图案表之前先 onVideoAddress、再 remapVideoRead。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "contracts/hardware/mapper-circuit.hpp"

namespace ember::logic::hardware::mapper_chips {

/** 背景图案表跟随名称表的电路。 */
class NametablePattern final : public contracts::hardware::MapperCircuit {
 public:
  /** 上电：没有名称表读图案表 1，取指跟踪清空。 */
  void reset() override;

  /** 写入：位 0 到 3 是各名称表的“读图案表 1”开关。 */
  void writeRegister(std::uint16_t address, std::uint8_t value) override;

  /** PPU 取指：记住最近的名称表地址，并在属性字节之后标记接下来两次图案表读取是背景的。 */
  void onVideoAddress(std::uint16_t address) override;

  [[nodiscard]] bool remapsVideoRead() const override { return true; }

  /** 背景的图案表读取按开关把位 12 置 1；其他情况原样返回。 */
  [[nodiscard]] std::uint16_t remapVideoRead(std::uint16_t address) override;

  /** 没有页号。 */
  [[nodiscard]] std::size_t bankSize(contracts::hardware::BankSpace space, std::uint16_t address) const override;
  [[nodiscard]] unsigned bank(contracts::hardware::BankSpace space, std::uint16_t address) const override;

  /** 内部状态：mask（各名称表的开关）。 */
  [[nodiscard]] std::vector<contracts::hardware::CircuitStateField> state() const override;

 private:
  /** 各名称表的“读图案表 1”开关，位 n 对应名称表 n。 */
  std::uint8_t mask_{0};
  /** 最近一次名称表字节的地址。 */
  std::uint16_t tileAddress_{0};
  /** 属性字节之后还没有读的背景图案读取次数（0 到 2）。 */
  std::uint8_t pendingPatterns_{0};
  /** 当前这次图案表读取是不是背景的。 */
  bool backgroundFetch_{false};
};

}  // namespace ember::logic::hardware::mapper_chips
