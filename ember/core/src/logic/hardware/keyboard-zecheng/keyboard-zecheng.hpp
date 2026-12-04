/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-zecheng.hpp
 * 说明：泽诚类键盘：11 行 8 列的矩阵，经 $4016 选行与列，读 $4017 位 1 逐个读出一行里的 8 个键；金旺学习卡用同一张键位表，扫描写法不同。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：读 $4017：每读一次得到当前行的下一个键（列号加 1），第 8 次之后得到没有键；行号超过 10 时读不到键；
 *       泽诚写法：写 $00 回到第 0 行并“上膛”，$05 回到第 0 行并“解除上膛”，$02 与 $07 让列回到 0，
 *       $03 在上膛时让列回到 0、未上膛时下一行，$06 在上膛时下一行；行号超过 12 回到 0；键按下时位 1 为 1；
 *       金旺写法：写 $07 回到第 0 行，$04 让列回到 0，$05 下一行（超过 12 回到 0），行号超过 9 时读不到键；键按下时位 1 为 0；
 *       键位按 PC 键盘的物理位置对应键位名；左右两个 Shift、Ctrl、Alt 对应同一个键；本模块只管矩阵，不挂总线。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace ember::logic::hardware {

/** 泽诚类键盘。 */
class KeyboardZecheng final {
 public:
  /** 扫描写法。 */
  enum class Protocol : std::uint8_t { Zecheng, Kingwon };

  /** 矩阵的行数与列数。 */
  static constexpr unsigned ROWS = 11;
  static constexpr unsigned COLUMNS = 8;
  /** 读 $4017 时本键盘驱动的位（位 1）。 */
  static constexpr std::uint8_t DATA_MASK = 0x02;

  /**
   * @param protocol 扫描写法，默认泽诚。
   */
  explicit KeyboardZecheng(Protocol protocol = Protocol::Zecheng) : protocol_(protocol) {}

  /** 写 $4016：按扫描写法移动行与列。 */
  void write(std::uint8_t value);

  /**
   * 读 $4017 的位 1：当前行的下一个键，列号加 1；泽诚写法键按下为 1，金旺写法键按下为 0；
   * 没有键、没有这一列或行号超出时，泽诚写法得到 0，金旺写法得到 1。
   */
  [[nodiscard]] std::uint8_t read();

  /**
   * 按下或松开一个键。
   *
   * @param code 物理键位，取 KeyboardEvent.code。
   * @param down 是否按下。
   * @return 键盘上有这个键位返回 true；没有时什么也不做，返回 false。
   */
  bool setKey(std::string_view code, bool down);

  /** 松开全部按键。 */
  void releaseAll();

  /** 复位扫描位置（上电与复位时）；按键保持。 */
  void reset();

  /** 当前的行号与列号，供测试。 */
  [[nodiscard]] unsigned row() const { return row_; }
  [[nodiscard]] unsigned column() const { return column_; }

 private:
  Protocol protocol_;
  unsigned row_{0};
  unsigned column_{0};
  /** 泽诚写法的“上膛”标志。 */
  bool armed_{false};
  std::array<std::array<bool, COLUMNS>, ROWS> keys_{};
};

}  // namespace ember::logic::hardware
