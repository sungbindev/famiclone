/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-zecheng.cpp
 * 说明：泽诚类键盘的实现：扫描写法与键位表。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "logic/hardware/keyboard-zecheng/keyboard-zecheng.hpp"

namespace ember::logic::hardware {

namespace {

/** 写 $4016 的值。 */
constexpr std::uint8_t ZECHENG_ARM = 0x00;
constexpr std::uint8_t ZECHENG_REWIND_COLUMN = 0x02;
constexpr std::uint8_t ZECHENG_STEP = 0x03;
constexpr std::uint8_t ZECHENG_DISARM = 0x05;
constexpr std::uint8_t ZECHENG_STEP_ARMED = 0x06;
constexpr std::uint8_t ZECHENG_REWIND_COLUMN_ALT = 0x07;
constexpr std::uint8_t KINGWON_REWIND_COLUMN = 0x04;
constexpr std::uint8_t KINGWON_NEXT_ROW = 0x05;
constexpr std::uint8_t KINGWON_FIRST_ROW = 0x07;

/** 行号超过这个值回到第 0 行。 */
constexpr unsigned LAST_ROW = 12;
/** 金旺写法读得到键的最后一行。 */
constexpr unsigned KINGWON_LAST_KEY_ROW = 9;

/** 一个键位：PC 的键位名（KeyboardEvent.code）与它在矩阵里的位置。 */
struct KeyPosition {
  const char* code;
  std::uint8_t row;
  std::uint8_t column;
};

/** 键位表。 */
const KeyPosition* keyTable(std::size_t& count) {
  static const KeyPosition table[] = {
      {"KeyZ", 0, 0}, {"KeyA", 0, 1}, {"KeyQ", 0, 2}, {"Digit1", 0, 3}, {"ShiftLeft", 0, 4}, {"ShiftRight", 0, 4}, {"CapsLock", 0, 5}, {"Tab", 0, 6}, {"Backquote", 0, 7},
      {"KeyC", 1, 0}, {"KeyD", 1, 1}, {"KeyE", 1, 2}, {"Digit3", 1, 3}, {"KeyX", 1, 4}, {"KeyS", 1, 5}, {"KeyW", 1, 6}, {"Digit2", 1, 7},
      {"KeyB", 2, 0}, {"KeyG", 2, 1}, {"KeyT", 2, 2}, {"Digit5", 2, 3}, {"KeyV", 2, 4}, {"KeyF", 2, 5}, {"KeyR", 2, 6}, {"Digit4", 2, 7},
      {"KeyM", 3, 0}, {"KeyJ", 3, 1}, {"KeyU", 3, 2}, {"Digit7", 3, 3}, {"KeyN", 3, 4}, {"KeyH", 3, 5}, {"KeyY", 3, 6}, {"Digit6", 3, 7},
      {"Period", 4, 0}, {"KeyL", 4, 1}, {"KeyO", 4, 2}, {"Digit9", 4, 3}, {"Comma", 4, 4}, {"KeyK", 4, 5}, {"KeyI", 4, 6}, {"Digit8", 4, 7},
      {"Backslash", 5, 0}, {"Quote", 5, 1}, {"BracketLeft", 5, 2}, {"Minus", 5, 3}, {"Slash", 5, 4}, {"Semicolon", 5, 5}, {"KeyP", 5, 6}, {"Digit0", 5, 7},
      {"End", 6, 0}, {"ArrowLeft", 6, 1}, {"Home", 6, 2}, {"Backspace", 6, 4}, {"Enter", 6, 5}, {"BracketRight", 6, 6}, {"Equal", 6, 7},
      {"PageDown", 7, 0}, {"ArrowRight", 7, 1}, {"PageUp", 7, 2}, {"Escape", 7, 3}, {"ArrowDown", 7, 4}, {"Numpad5", 7, 5}, {"ArrowUp", 7, 6},
      {"Delete", 8, 0}, {"NumpadEnter", 8, 3}, {"Insert", 8, 4}, {"Space", 8, 5}, {"AltLeft", 8, 6}, {"AltRight", 8, 6}, {"ControlLeft", 8, 7}, {"ControlRight", 8, 7},
      {"F8", 9, 0}, {"F7", 9, 1}, {"F6", 9, 2}, {"F5", 9, 3}, {"F4", 9, 4}, {"F3", 9, 5}, {"F2", 9, 6}, {"F1", 9, 7},
      {"NumpadAdd", 10, 0}, {"NumpadSubtract", 10, 1}, {"NumpadMultiply", 10, 2}, {"NumpadDivide", 10, 3}, {"F12", 10, 4}, {"F11", 10, 5}, {"F10", 10, 6}, {"F9", 10, 7}};
  count = sizeof(table) / sizeof(table[0]);
  return table;
}

}  // namespace

/** 复位扫描位置，按键保持。 */
void KeyboardZecheng::reset() {
  row_ = 0;
  column_ = 0;
  armed_ = false;
}

/** 泽诚写法与金旺写法各按自己的写入值移动行与列，不认识的值不动。 */
void KeyboardZecheng::write(std::uint8_t value) {
  if (protocol_ == Protocol::Kingwon) {
    if (value == KINGWON_REWIND_COLUMN) {
      column_ = 0;
    } else if (value == KINGWON_NEXT_ROW) {
      if (++row_ > LAST_ROW) row_ = 0;
    } else if (value == KINGWON_FIRST_ROW) {
      row_ = 0;
    }
    return;
  }
  switch (value) {
    case ZECHENG_ARM:
      armed_ = true;
      row_ = 0;
      break;
    case ZECHENG_REWIND_COLUMN:
    case ZECHENG_REWIND_COLUMN_ALT:
      column_ = 0;
      break;
    case ZECHENG_STEP:
      if (armed_) {
        column_ = 0;
      } else if (++row_ > LAST_ROW) {
        row_ = 0;
      }
      break;
    case ZECHENG_DISARM:
      armed_ = false;
      row_ = 0;
      break;
    case ZECHENG_STEP_ARMED:
      if (armed_ && ++row_ > LAST_ROW) row_ = 0;
      break;
    default:
      break;
  }
}

/** 取当前行的下一个键；行号超出时不动列号，也读不到键。 */
std::uint8_t KeyboardZecheng::read() {
  const bool kingwon = protocol_ == Protocol::Kingwon;
  const unsigned lastRow = kingwon ? KINGWON_LAST_KEY_ROW : ROWS - 1;
  bool pressed = false;
  if (row_ <= lastRow) {
    const unsigned column = column_++;
    pressed = column < COLUMNS && keys_[row_][column];
  }
  return static_cast<std::uint8_t>(pressed != kingwon ? DATA_MASK : 0);
}

/** 按键位表找到所有对应的位置（左右 Shift 等对应同一个键）。 */
bool KeyboardZecheng::setKey(std::string_view code, bool down) {
  std::size_t count = 0;
  const KeyPosition* table = keyTable(count);
  bool found = false;
  for (std::size_t index = 0; index < count; ++index) {
    if (code == table[index].code) {
      keys_[table[index].row][table[index].column] = down;
      found = true;
    }
  }
  return found;
}

/** 松开全部按键。 */
void KeyboardZecheng::releaseAll() {
  for (auto& row : keys_) row.fill(false);
}

}  // namespace ember::logic::hardware
