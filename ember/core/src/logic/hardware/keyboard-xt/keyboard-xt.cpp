/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-xt.cpp
 * 说明：XT 键盘的实现：键位表、每帧同步与命令。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/keyboard-xt/keyboard-xt.hpp"

namespace ember::logic::hardware {

namespace {

/** 写 $4016 的命令。 */
constexpr std::uint8_t COMMAND_ASK_HIGH = 0x05;
constexpr std::uint8_t COMMAND_IDLE = 0x06;
constexpr std::uint8_t COMMAND_ASK_LOW = 0x07;

/** 扫描码里的松开标志。 */
constexpr std::uint8_t BREAK_FLAG = 0x80;

/** 一个键位：PC 的键位名（KeyboardEvent.code）与它的 XT 扫描码。 */
struct KeyScan {
  const char* code;
  std::uint8_t scan;
};

/** 键位表：带扩展前缀的键与原键共用扫描码。 */
const std::vector<KeyScan>& keyTable() {
  static const std::vector<KeyScan> table = {
      {"Escape", 0x01}, {"Digit1", 0x02}, {"Digit2", 0x03}, {"Digit3", 0x04}, {"Digit4", 0x05}, {"Digit5", 0x06}, {"Digit6", 0x07}, {"Digit7", 0x08},
      {"Digit8", 0x09}, {"Digit9", 0x0A}, {"Digit0", 0x0B}, {"Minus", 0x0C}, {"Equal", 0x0D}, {"Backspace", 0x0E}, {"Tab", 0x0F},
      {"KeyQ", 0x10}, {"KeyW", 0x11}, {"KeyE", 0x12}, {"KeyR", 0x13}, {"KeyT", 0x14}, {"KeyY", 0x15}, {"KeyU", 0x16}, {"KeyI", 0x17},
      {"KeyO", 0x18}, {"KeyP", 0x19}, {"BracketLeft", 0x1A}, {"BracketRight", 0x1B}, {"Enter", 0x1C}, {"NumpadEnter", 0x1C},
      {"ControlLeft", 0x1D}, {"ControlRight", 0x1D},
      {"KeyA", 0x1E}, {"KeyS", 0x1F}, {"KeyD", 0x20}, {"KeyF", 0x21}, {"KeyG", 0x22}, {"KeyH", 0x23}, {"KeyJ", 0x24}, {"KeyK", 0x25}, {"KeyL", 0x26},
      {"Semicolon", 0x27}, {"Quote", 0x28}, {"Backquote", 0x29}, {"ShiftLeft", 0x2A}, {"Backslash", 0x2B},
      {"KeyZ", 0x2C}, {"KeyX", 0x2D}, {"KeyC", 0x2E}, {"KeyV", 0x2F}, {"KeyB", 0x30}, {"KeyN", 0x31}, {"KeyM", 0x32},
      {"Comma", 0x33}, {"Period", 0x34}, {"Slash", 0x35}, {"NumpadDivide", 0x35}, {"ShiftRight", 0x36}, {"NumpadMultiply", 0x37},
      {"AltLeft", 0x38}, {"AltRight", 0x38}, {"Space", 0x39}, {"CapsLock", 0x3A},
      {"F1", 0x3B}, {"F2", 0x3C}, {"F3", 0x3D}, {"F4", 0x3E}, {"F5", 0x3F}, {"F6", 0x40}, {"F7", 0x41}, {"F8", 0x42}, {"F9", 0x43}, {"F10", 0x44},
      {"NumLock", 0x45}, {"ScrollLock", 0x46},
      {"Numpad7", 0x47}, {"Home", 0x47}, {"Numpad8", 0x48}, {"ArrowUp", 0x48}, {"Numpad9", 0x49}, {"PageUp", 0x49}, {"NumpadSubtract", 0x4A},
      {"Numpad4", 0x4B}, {"ArrowLeft", 0x4B}, {"Numpad5", 0x4C}, {"Numpad6", 0x4D}, {"ArrowRight", 0x4D}, {"NumpadAdd", 0x4E},
      {"Numpad1", 0x4F}, {"End", 0x4F}, {"Numpad2", 0x50}, {"ArrowDown", 0x50}, {"Numpad3", 0x51}, {"PageDown", 0x51},
      {"Numpad0", 0x52}, {"Insert", 0x52}, {"NumpadDecimal", 0x53}, {"Delete", 0x53}, {"F11", 0x57}, {"F12", 0x58}};
  return table;
}

}  // namespace

KeyboardXt::KeyboardXt() : pressed_(keyTable().size(), false) {}

/** 命令与报告清空，按键保持。 */
void KeyboardXt::reset() {
  scan_ = 0;
  previousScan_ = 0;
  enabled_ = false;
  highRequested_ = false;
  lowRequested_ = false;
  highAsked_ = false;
  lowAsked_ = false;
}

/** 键位表里同名的所有键位一起按下或松开。 */
bool KeyboardXt::setKey(std::string_view code, bool down) {
  const auto& table = keyTable();
  bool found = false;
  for (std::size_t index = 0; index < table.size(); ++index) {
    if (code == table[index].code) {
      pressed_[index] = down;
      found = true;
    }
  }
  return found;
}

/** 松开全部按键。 */
void KeyboardXt::releaseAll() { pressed_.assign(pressed_.size(), false); }

/** 有键按着就报扫描码最小的那个；没有键按着就报一次上一个键的松开码，之后不再报。 */
void KeyboardXt::sync() {
  enabled_ = false;
  previousScan_ = scan_;
  const auto& table = keyTable();
  int best = -1;
  for (std::size_t index = 0; index < table.size(); ++index) {
    if (pressed_[index] && (best < 0 || table[index].scan < best)) best = table[index].scan;
  }
  if (best >= 0) {
    scan_ = static_cast<std::uint8_t>(best & 0x7F);
    enabled_ = true;
  }
  if (!enabled_) {
    scan_ = static_cast<std::uint8_t>(previousScan_ | BREAK_FLAG);
    enabled_ = true;
  }
  // 松开码上一帧已经报过：什么也不报，直到有键按下。
  if ((previousScan_ & BREAK_FLAG) != 0) enabled_ = false;
}

/** 只认 $05、$06、$07，其他值（程序在读手柄时也会写）忽略。 */
void KeyboardXt::write(std::uint8_t value) {
  switch (value) {
    case COMMAND_ASK_HIGH:
      highRequested_ = true;
      lowRequested_ = false;
      highAsked_ = true;
      break;
    case COMMAND_IDLE:
      highRequested_ = false;
      lowRequested_ = false;
      highAsked_ = false;
      lowAsked_ = false;
      break;
    case COMMAND_ASK_LOW:
      highRequested_ = false;
      lowRequested_ = true;
      lowAsked_ = true;
      break;
    default:
      break;
  }
}

/** 位 1：高、低两个半字节都已经被要过。 */
std::uint8_t KeyboardXt::read4016() const { return highAsked_ && lowAsked_ ? 0x02 : 0x00; }

/** 被要的半字节：取反后移位，位 4 带着半字节最高位的反相。 */
std::uint8_t KeyboardXt::read4017() const {
  if (!enabled_) return 0;
  if (highRequested_) {
    const unsigned high = scan_ & 0xF0U;
    return static_cast<std::uint8_t>(((high ^ 0xFFU) >> 3) & (high > 0x70U ? 0x0FU : 0x1FU));
  }
  if (lowRequested_) {
    const unsigned low = scan_ & 0x0FU;
    return static_cast<std::uint8_t>((((low ^ 0xFFU) << 1) & 0x0FU) | (low > 7U ? 0x00U : 0x10U));
  }
  return 0;
}

}  // namespace ember::logic::hardware
