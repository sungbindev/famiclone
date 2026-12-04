/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-subor-device.hpp
 * 说明：设备类型 keyboard-subor：小霸王学习卡的键盘，13 个扫描位置的矩阵，写 $4016 选位置与半边，读 $4017 位 1-4 得到 4 个键。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：选项 layout：full（默认）、reduced、extended、bt686，各自的接线见 logic/hardware/keyboard-sb97/keyboard-sb97.hpp；
 *       altAtEnd（布尔，默认 false）：reduced 时 Alt 也接在 End 键的位置；
 *       寄存器 scan（写）、data（读）；状态 position、firstHalf。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <memory>
#include <string>

#include "contracts/hardware/cartridge-hardware.hpp"

namespace ember::bootstrap::devices {

/** 检查 keyboard-subor 的声明：选项名与取值、键位表的目标键位要在键盘上；合格返回空字符串。 */
std::string checkKeyboardSubor(const contracts::hardware::HardwareDevice& spec);

/** 创建 keyboard-subor；键盘不需要主机资源，environment 不用。 */
std::unique_ptr<contracts::hardware::PortDevice> createKeyboardSubor(
    const contracts::hardware::HardwareDevice& spec,
    const contracts::hardware::DeviceEnvironment& environment);

}  // namespace ember::bootstrap::devices
