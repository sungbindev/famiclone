/*
 * ------------------------------------------------------------------------
 * 名称：bitmap-text.hpp
 * 说明：位图文字显示电路（实现 MapperCircuit 契约）：打开后，背景图块的图案按“一格 16 字节、左右两列各取一半”的单色字模读取；不含存储。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：写寄存器（任意地址）：值不为 0 打开位图模式，为 0 关闭；
 *       背景图块的取指顺序是名称表字节、属性字节、图案低位平面、图案高位平面，电路据此认出“紧跟在属性字节之后的两次图案表读取”是背景的，精灵的读取之前没有属性字节，不改写；
 *       位图模式下背景的这两次读取改读同一个字节：图案地址的位 12 取名称表地址的位 9（屏幕上半 16 行用图案表 0，下半用图案表 1），位 3 取名称表地址的位 0（偶数列取每格的前 8 字节，奇数列取后 8 字节），
 *       其余位照旧，所以两个位平面得到同一个字节，每个像素只有颜色 0 与 3；改写只影响 PPU 的取指，不改变图案存储区里的内容；
 *       电路不挂总线，由使用它的卡带在 PPU 每次读图案表之前先 onVideoAddress、再 remapVideoRead。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "contracts/hardware/mapper-circuit.hpp"

namespace ember::logic::hardware::mapper_chips {

/** 位图文字显示电路。 */
class BitmapText final : public contracts::hardware::MapperCircuit {
 public:
  /** 上电：位图模式关闭，取指跟踪清空。 */
  void reset() override;

  /** 写入：值不为 0 打开位图模式，为 0 关闭。 */
  void writeRegister(std::uint16_t address, std::uint8_t value) override;

  /** PPU 取指：记住最近的名称表地址，并在属性字节之后标记接下来两次图案表读取是背景的。 */
  void onVideoAddress(std::uint16_t address) override;

  [[nodiscard]] bool remapsVideoRead() const override { return true; }

  /** 位图模式下，背景的图案表读取改读由名称表地址决定的字节；其他情况原样返回。 */
  [[nodiscard]] std::uint16_t remapVideoRead(std::uint16_t address) override;

  /** 没有页号。 */
  [[nodiscard]] std::size_t bankSize(contracts::hardware::BankSpace space, std::uint16_t address) const override;
  [[nodiscard]] unsigned bank(contracts::hardware::BankSpace space, std::uint16_t address) const override;

  /** 内部状态：textMode（位图模式是否打开）。 */
  [[nodiscard]] std::vector<contracts::hardware::CircuitStateField> state() const override;

 private:
  bool textMode_{false};
  /** 最近一次名称表字节的地址。 */
  std::uint16_t tileAddress_{0};
  /** 属性字节之后还没有读的背景图案读取次数（0 到 2）。 */
  std::uint8_t pendingPatterns_{0};
  /** 当前这次图案表读取是不是背景的。 */
  bool backgroundFetch_{false};
};

}  // namespace ember::logic::hardware::mapper_chips
