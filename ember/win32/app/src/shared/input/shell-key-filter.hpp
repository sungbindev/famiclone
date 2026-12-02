/*
 * ------------------------------------------------------------------------
 * 名称：shell-key-filter.hpp
 * 说明：键盘独占期间的按键分流：带 Ctrl 或 Alt 且已登记为外壳快捷键的组合键留给外壳，
 *       其余按键（含直接按的 F1 到 F12）都交给机器。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-03
 * 备注：是不是外壳的快捷键由调用方给出的函数回答（回答的同时外壳执行命令）；
 *       留给外壳的键按住不放的重复按下与对应的松开也一并留下，不会漏到机器里；
 *       只有 Shift 的组合不算快捷键，Meta 不参与；规则见 docs/05-界面.md 第 5、7 节。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <functional>
#include <set>
#include <string_view>

namespace ember::win32::shared {

/** 独占键盘期间的按键分流。 */
class ShellKeyFilter {
 public:
  /**
   * 回答一个组合键是不是外壳的快捷键：
   * 参数是虚拟键码与 kShortcutCtrl 等修饰键位的和，是的话外壳已经执行。
   */
  using Handler = std::function<bool(int virtualKey, unsigned modifiers)>;

  /**
   * 处理一次按键。
   * @param code 键位名。
   * @param up 是否是松开。
   * @param virtualKey Windows 虚拟键码，为 0 时不问外壳。
   * @param commandModifiers 此刻按着的 Ctrl、Alt、
   *   Meta 键（commandModifierBit 的位或，包含这次按键本身的变化）。
   * @param exclusive 键盘是否独占；不独占时只记录 Shift 的状态，不拦任何键。
   * @param handler 询问外壳，没有时不拦。
   * @returns 真表示这个按键留给了外壳，不要上报给机器。
   */
  [[nodiscard]] bool takes(std::string_view code, bool up, int virtualKey, unsigned commandModifiers, bool exclusive, const Handler& handler);

  /** 重新开始采集：忘掉按着的 Shift 与留给外壳的键。 */
  void reset();

 private:
  /** 按着的 Shift 键（左右各一位）。 */
  unsigned shiftKeys_{0};
  /** 已留给外壳、还没松开的键。 */
  std::set<std::string_view> held_;
};

}  // namespace ember::win32::shared
