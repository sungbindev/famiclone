/*
 * ------------------------------------------------------------------------
 * 名称：nametable-font.hpp
 * 说明：字库显示电路（实现 MapperCircuit 契约）：背景图块的图案按名称表里的字节从图案 ROM（字库）取字模；不含存储。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：写寄存器（任意地址）选方式：
 *       0 关闭，图案表照窗口译码读取；
 *       1 单平面：整个图案表都由图案 ROM 的一个平面给出（每个图块 8 字节，图案地址的位 3 选高低两个 64K，位 12 不参与），背景与精灵都这样；
 *       2 字库页（单平面）：背景图块用名称表页 1（地址位 10 为 1 的那一页）里同位置的字节（取低 6 位）当字模号的高位，名称表字节当低位，两个位平面读到同一个字节；精灵仍按方式 1；
 *       3 字库页（单色）：背景图块用名称表页 1 里同位置的字节当字模页：为 1 时图案表照窗口译码读取，否则高位平面读 0，低位平面从图案 ROM 取一个 16 字节图块的前 8 字节或后 8 字节（页的位 5 选）；精灵照窗口译码；
 *       名称表页 1 的内容由使用电路的卡带放在自己的名称表里；
 *       背景的认法与位图文字电路相同：属性字节之后的两次图案表读取是背景的；电路不挂总线，由使用它的卡带在 PPU 每次读图案表时先 onVideoAddress、再 readVideo。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "contracts/hardware/mapper-circuit.hpp"

namespace ember::logic::hardware::mapper_chips {

/** 字库显示电路。 */
class NametableFont final : public contracts::hardware::MapperCircuit {
 public:
  /** 上电：关闭，取指跟踪清空。 */
  void reset() override;

  /** 写入：选择方式（0 到 3，其他值按 0）。 */
  void writeRegister(std::uint16_t address, std::uint8_t value) override;

  /** PPU 取指：记住最近的名称表地址，并在属性字节之后标记接下来两次图案表读取是背景的。 */
  void onVideoAddress(std::uint16_t address) override;

  [[nodiscard]] bool readsVideo() const override { return true; }

  /** 按当前方式从图案 ROM 取字模；不接管的读取返回空。 */
  [[nodiscard]] std::optional<std::uint8_t> readVideo(std::uint16_t address, const contracts::hardware::VideoSource& source) override;

  /** 没有页号。 */
  [[nodiscard]] std::size_t bankSize(contracts::hardware::BankSpace space, std::uint16_t address) const override;
  [[nodiscard]] unsigned bank(contracts::hardware::BankSpace space, std::uint16_t address) const override;

  /** 内部状态：mode（方式）。 */
  [[nodiscard]] std::vector<contracts::hardware::CircuitStateField> state() const override;

 private:
  std::uint8_t mode_{0};
  /** 最近一次名称表字节的地址。 */
  std::uint16_t tileAddress_{0};
  /** 属性字节之后还没有读的背景图案读取次数（0 到 2）。 */
  std::uint8_t pendingPatterns_{0};
  /** 当前这次图案表读取是不是背景的。 */
  bool backgroundFetch_{false};
};

}  // namespace ember::logic::hardware::mapper_chips
