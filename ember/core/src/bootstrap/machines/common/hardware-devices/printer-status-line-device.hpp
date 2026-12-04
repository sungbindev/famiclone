/*
 * ------------------------------------------------------------------------
 * 名称：printer-status-line-device.hpp
 * 说明：设备类型 printer-status-line：把主机并口上打印机的一根状态线接到输入口 $4016 或 $4017 的一位上。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：选项 address（整数 4022 或 4023，即 $4016 或 $4017，默认 4022）、bit（0 到 7，默认 0）、
 *       signal（busyN、ack、paperOut、select、error，默认 busyN）、invert（布尔，默认 false，取反后接线）；
 *       线为高时该位驱动为 1，为低时不驱动（与手柄口的位按线或叠加）。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <memory>
#include <string>

#include "contracts/hardware/cartridge-hardware.hpp"

namespace ember::bootstrap::devices {

/** 检查 printer-status-line 的声明：选项名、类型与取值；合格返回空字符串。 */
std::string checkPrinterStatusLine(const contracts::hardware::HardwareDevice& spec);

/** 创建 printer-status-line，environment 要提供主机的并口。 */
std::unique_ptr<contracts::hardware::PortDevice> createPrinterStatusLine(
    const contracts::hardware::HardwareDevice& spec,
    const contracts::hardware::DeviceEnvironment& environment);

}  // namespace ember::bootstrap::devices
