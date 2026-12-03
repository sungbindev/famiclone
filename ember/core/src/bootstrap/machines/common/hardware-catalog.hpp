/*
 * ------------------------------------------------------------------------
 * 名称：hardware-catalog.hpp
 * 说明：组装根：设备目录的实现。登记主机里已有的、能接在输入口或卡带地址范围内的设备，插件清单的 hardware 按类型名引用。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：设备的实现在 logic/hardware，这里只负责按类型名创建并把它们包装成统一的设备接口（见 contracts/hardware/cartridge-hardware.hpp）；增加设备时在 hardware-catalog.cpp 登记。
 *       输入口设备：keyboard-subor（小霸王学习卡的键盘，13 个扫描位置的矩阵）、keyboard-fc（Family BASIC 键盘）；
 *       卡带地址范围内的设备：speech-lpc（语音芯片，选项 variant：subor、bbg、yuxing、bung）、fdc-upd765（软驱控制器，接软驱 A，寄存器 r0 到 r7 是控制器的寄存器号）。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "contracts/hardware/cartridge-hardware.hpp"

namespace ember::bootstrap {

/** 程序自带的设备目录。 */
class StandardHardwareCatalog final : public contracts::hardware::HardwareCatalog {
 public:
  [[nodiscard]] bool knows(contracts::hardware::DeviceRole role, std::string_view type) const override;
  [[nodiscard]] std::string check(contracts::hardware::DeviceRole role, const contracts::hardware::HardwareDevice& spec) const override;
  [[nodiscard]] std::unique_ptr<contracts::hardware::PortDevice> createPort(const contracts::hardware::HardwareDevice& spec, const contracts::hardware::DeviceEnvironment& environment) const override;
  [[nodiscard]] std::unique_ptr<contracts::hardware::CartridgeDevice> createBus(const contracts::hardware::HardwareDevice& spec, const contracts::hardware::DeviceEnvironment& environment) const override;
};

}  // namespace ember::bootstrap
