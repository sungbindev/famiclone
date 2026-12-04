/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-zecheng-device.cpp
 * 说明：设备类型 keyboard-zecheng 的实现，见 keyboard-zecheng-device.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/keyboard-zecheng-device.hpp"

#include <string_view>

#include "bootstrap/machines/common/hardware-devices/scanned-keyboard-device.hpp"
#include "logic/hardware/keyboard-zecheng/keyboard-zecheng.hpp"

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

namespace {

/** 泽诚类键盘的设备类型名与状态。 */
struct ZechengKeyboardTraits {
  static constexpr std::string_view TYPE = "keyboard-zecheng";

  /** 当前的行号与列号。 */
  static std::uint32_t state(const logic::hardware::KeyboardZecheng& keyboard, std::string_view name) {
    if (name == "row") return keyboard.row();
    if (name == "column") return keyboard.column();
    unknownRegister(TYPE, name);
  }
};

/** 选项 protocol 的文字换成扫描写法，不认识的当作泽诚。 */
logic::hardware::KeyboardZecheng::Protocol protocolOf(const hw::HardwareDevice& spec) {
  return textOption(spec, "protocol", "zecheng") == "kingwon" ? logic::hardware::KeyboardZecheng::Protocol::Kingwon
                                                              : logic::hardware::KeyboardZecheng::Protocol::Zecheng;
}

}  // namespace

/** 核对选项名与取值，再核对键位表。 */
std::string checkKeyboardZecheng(const hw::HardwareDevice& spec) {
  if (const std::string problem = checkOptionNames(spec, {"protocol"}); !problem.empty()) return problem;
  const std::string protocol = textOption(spec, "protocol", "zecheng");
  if (protocol != "zecheng" && protocol != "kingwon") return "选项 protocol 只能是 zecheng、kingwon";
  return checkKeymap<logic::hardware::KeyboardZecheng>(spec);
}

/** 创建泽诚类键盘设备。 */
std::unique_ptr<hw::PortDevice> createKeyboardZecheng(const hw::HardwareDevice& spec,
                                                      const hw::DeviceEnvironment& environment) {
  static_cast<void>(environment);
  return std::make_unique<ScannedKeyboardDevice<logic::hardware::KeyboardZecheng, ZechengKeyboardTraits>>(
      spec, logic::hardware::KeyboardZecheng(protocolOf(spec)));
}

}  // namespace ember::bootstrap::devices
