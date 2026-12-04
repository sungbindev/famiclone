/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-xt.hpp
 * 说明：直接接在输入口上的 XT 键盘：每帧把按着的一个键的扫描码送给程序，程序经 $4016 的命令分两次（高半字节、低半字节）取走。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：扫描码是 PC/XT 的第一套扫描码；同时按着几个键时只报扫描码最小的一个；带扩展前缀的键报成与它共用扫描码的那个键
 *       （方向键报成小键盘的 8、4、6、2），位 7 是松开标志，所以扩展键与原键没有区别；
 *       每帧同步一次（sync）：有键按着，报它的扫描码；没有键按着，报一次“最近那个键的松开码”（扫描码加位 7），之后不再报，直到有键按下；
 *       松开码之后的那一帧什么也不报（哪怕这时已经有键按下），再下一帧起照常报；
 *       写 $4016 的命令：$05 要高半字节（并翻转 out 标志），$07 要低半字节（并翻转 out 标志），$06 回到空闲，其他值忽略；
 *       读 $4016 的位 1 在高、低两个半字节都要过之后为 1；读 $4017 是被要的半字节：高半字节取反后右移 3 位，
 *       位 4 在高半字节的最高位为 0 时为 1；低半字节取反后左移 1 位，位 4 在低半字节不大于 7 时为 1；没有报告时为 0。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace ember::logic::hardware {

/** 直接接在输入口上的 XT 键盘。 */
class KeyboardXt final {
 public:
  KeyboardXt();

  /** 回到刚上电的样子：命令与报告清空，按键保持。 */
  void reset();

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

  /** 每帧同步一次：按现在按着的键定出这一帧要报的扫描码。 */
  void sync();

  /** 写 $4016：只认 $05、$06、$07。 */
  void write(std::uint8_t value);

  /** 读 $4016：位 1 表示高、低两个半字节都已经被要过。 */
  [[nodiscard]] std::uint8_t read4016() const;

  /** 读 $4017：被要的半字节（没有报告或没有被要时为 0）。 */
  [[nodiscard]] std::uint8_t read4017() const;

  /** 这一帧报的扫描码（含位 7 的松开标志），供测试。 */
  [[nodiscard]] std::uint8_t scanCode() const { return scan_; }
  /** 这一帧是否有报告，供测试。 */
  [[nodiscard]] bool reporting() const { return enabled_; }

 private:
  /** 每个键位是否按下，下标同键位表。 */
  std::vector<bool> pressed_;
  std::uint8_t scan_{0};
  std::uint8_t previousScan_{0};
  bool enabled_{false};
  bool highRequested_{false};
  bool lowRequested_{false};
  bool highAsked_{false};
  bool lowAsked_{false};
};

}  // namespace ember::logic::hardware
