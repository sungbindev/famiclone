/*
 * ------------------------------------------------------------------------
 * 名称：shell-key-filter.cpp
 * 说明：键盘独占期间按键分流的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-03
 * 备注：无。
 * ------------------------------------------------------------------------
 */

#include "shared/input/shell-key-filter.hpp"

#include "shared/input/scan-code-table.hpp"
#include "shared/shortcut/shortcut.hpp"

namespace ember::win32::shared {

bool ShellKeyFilter::takes(std::string_view code, bool up, int virtualKey, unsigned commandModifiers, bool exclusive, const Handler& handler) {
  if (code == "ShiftLeft" || code == "ShiftRight") {
    const unsigned bit = code == "ShiftLeft" ? 1u : 2u;
    shiftKeys_ = up ? (shiftKeys_ & ~bit) : (shiftKeys_ | bit);
    return false;
  }
  if (!exclusive || commandModifierBit(code) != 0) return false;
  if (held_.count(code) != 0) {
    // 已留给外壳的键：按住不放的重复按下与松开都不再上报
    if (up) held_.erase(code);
    return true;
  }
  if (up || !handler || virtualKey == 0) return false;
  const unsigned modifiers = shortcutModifiers(commandModifiers, shiftKeys_ != 0);
  if ((modifiers & (kShortcutCtrl | kShortcutAlt)) == 0 || !handler(virtualKey, modifiers)) return false;
  held_.insert(code);
  return true;
}

void ShellKeyFilter::reset() {
  shiftKeys_ = 0;
  held_.clear();
}

}  // namespace ember::win32::shared
