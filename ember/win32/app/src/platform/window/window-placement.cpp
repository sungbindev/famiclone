/*
 * ------------------------------------------------------------------------
 * 名称：window-placement.cpp
 * 说明：窗口初始位置与大小的实现：居中到主显示器的工作区。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：无。
 * ------------------------------------------------------------------------
 */

#include "platform/window/window-placement.hpp"

#include <windows.h>

#include <algorithm>

namespace ember::win32::platform {

void placeWindow(void* window, int width, int height) {
  HWND hwnd = static_cast<HWND>(window);
  RECT area{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
  const int areaWidth = area.right - area.left;
  const int areaHeight = area.bottom - area.top;
  // 放不下时缩到工作区大小，不超出显示器
  width = std::min(width, areaWidth);
  height = std::min(height, areaHeight);
  const int x = area.left + (areaWidth - width) / 2;
  const int y = area.top + (areaHeight - height) / 2;
  SetWindowPos(hwnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

}  // namespace ember::win32::platform
