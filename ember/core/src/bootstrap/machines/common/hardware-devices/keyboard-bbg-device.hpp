/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-bbg-device.hpp
 * 说明：设备类型 keyboard-bbg：步步高键盘，13 个扫描位置的矩阵，写 $4016 选位置与半边，读 $4017 位 1-4 得到 4 个键。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：与步步高学习机整机用的是同一个键盘模块；寄存器 scan（写）、data（读）；状态 position、firstHalf。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <memory>
#include <string>

#include "contracts/hardware/cartridge-hardware.hpp"

namespace ember::bootstrap::devices {

/** 检查 keyboard-bbg 的声明（没有选项，键位表的目标键位要在键盘上）；合格返回空字符串。 */
std::string checkKeyboardBbg(const contracts::hardware::HardwareDevice& spec);

/** 创建 keyboard-bbg；键盘不需要主机资源，environment 不用。 */
std::unique_ptr<contracts::hardware::PortDevice> createKeyboardBbg(
    const contracts::hardware::HardwareDevice& spec,
    const contracts::hardware::DeviceEnvironment& environment);

}  // namespace ember::bootstrap::devices
