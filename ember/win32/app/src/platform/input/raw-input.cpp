/*
 * ------------------------------------------------------------------------
 * 名称：raw-input.cpp
 * 说明：原始输入采集的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：键盘溢出时系统给的占位扫描码（0xFF）与扫描码 0 不是按键，忽略。
 * ------------------------------------------------------------------------
 */

#include "platform/input/raw-input.hpp"

#include <windows.h>

namespace ember::win32::platform {

namespace {

/** 键盘设备的 HID 用法页与用法。 */
constexpr USHORT kUsagePageGeneric = 0x01;
constexpr USHORT kUsageKeyboard = 0x06;
/** 键盘溢出时系统给的占位扫描码。 */
constexpr USHORT kOverrunMakeCode = 0xFF;

}  // namespace

RawInputCapture::RawInputCapture(void* window, std::function<void(const RawKeyEvent&)> onKey) : window_(window), onKey_(std::move(onKey)) {}

RawInputCapture::~RawInputCapture() { setKeyboardCapture(false, false); }

bool RawInputCapture::setKeyboardCapture(bool enabled, bool exclusive) {
  exclusive = enabled && exclusive;
  if (enabled == keyboard_ && exclusive == keyboardExclusive_) return keyboard_;
  // 关闭时目标必须是空，系统才认；不独占时不带 RIDEV_NOLEGACY，传统键盘消息照常产生
  const DWORD flags = !enabled ? static_cast<DWORD>(RIDEV_REMOVE) : (exclusive ? static_cast<DWORD>(RIDEV_NOLEGACY) : 0);
  const RAWINPUTDEVICE device{kUsagePageGeneric, kUsageKeyboard, flags, enabled ? static_cast<HWND>(window_) : nullptr};
  if (RegisterRawInputDevices(&device, 1, sizeof(device)) == FALSE) return keyboard_;
  keyboard_ = enabled;
  keyboardExclusive_ = exclusive;
  return keyboard_;
}

bool RawInputCapture::handle(unsigned message, std::uintptr_t /*wParam*/, std::intptr_t lParam, std::intptr_t& /*result*/) {
  if (message != WM_INPUT) return false;
  RAWINPUT input{};
  UINT size = sizeof(input);
  const UINT read = GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER));
  if (read == static_cast<UINT>(-1)) return false;
  if (input.header.dwType == RIM_TYPEKEYBOARD) {
    const RAWKEYBOARD& key = input.data.keyboard;
    if (!keyboard_ || key.MakeCode == 0 || key.MakeCode == kOverrunMakeCode || !onKey_) return false;
    onKey_(RawKeyEvent{key.MakeCode, (key.Flags & RI_KEY_E0) != 0, (key.Flags & RI_KEY_E1) != 0, (key.Flags & RI_KEY_BREAK) != 0});
  }
  // 返回 false：窗口宿主继续交给系统的默认处理，系统借此做 WM_INPUT 的清理
  return false;
}

}  // namespace ember::win32::platform
