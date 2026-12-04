/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-zecheng-device.hpp
 * 说明：设备类型 keyboard-zecheng：泽诚类键盘，11 行 8 列的矩阵，写 $4016 选行与列，读 $4017 位 1 逐个读出键。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：选项 protocol：zecheng（默认）、kingwon，两种扫描写法见 logic/hardware/keyboard-zecheng/keyboard-zecheng.hpp；
 *       寄存器 scan（写）、data（读）；状态 row、column。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <memory>
#include <string>

#include "contracts/hardware/cartridge-hardware.hpp"

namespace ember::bootstrap::devices {

/** 检查 keyboard-zecheng 的声明：选项名、protocol 的取值与键位表；合格返回空字符串。 */
std::string checkKeyboardZecheng(const contracts::hardware::HardwareDevice& spec);

/** 创建 keyboard-zecheng；键盘不需要主机资源，environment 不用。 */
std::unique_ptr<contracts::hardware::PortDevice> createKeyboardZecheng(
    const contracts::hardware::HardwareDevice& spec,
    const contracts::hardware::DeviceEnvironment& environment);

}  // namespace ember::bootstrap::devices
