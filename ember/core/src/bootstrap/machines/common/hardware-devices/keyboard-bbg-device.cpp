/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-bbg-device.cpp
 * 说明：设备类型 keyboard-bbg 的实现，见 keyboard-bbg-device.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/keyboard-bbg-device.hpp"

#include <string_view>

#include "bootstrap/machines/common/hardware-devices/scanned-keyboard-device.hpp"
#include "logic/hardware/keyboard-bbg/keyboard-bbg.hpp"

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

namespace {

/** 步步高键盘的设备类型名与状态。 */
struct BbgKeyboardTraits {
  static constexpr std::string_view TYPE = "keyboard-bbg";

  /** 当前扫描位置与是否在前半边。 */
  static std::uint32_t state(const logic::hardware::KeyboardBbg& keyboard, std::string_view name) {
    if (name == "position") return keyboard.position();
    if (name == "firstHalf") return keyboard.firstHalf() ? 1U : 0U;
    unknownRegister(TYPE, name);
  }
};

}  // namespace

/** 键盘没有选项，只核对键位表。 */
std::string checkKeyboardBbg(const hw::HardwareDevice& spec) {
  if (const std::string problem = checkOptionNames(spec, {}); !problem.empty()) return problem;
  return checkKeymap<logic::hardware::KeyboardBbg>(spec);
}

/** 创建步步高键盘设备。 */
std::unique_ptr<hw::PortDevice> createKeyboardBbg(const hw::HardwareDevice& spec,
                                                  const hw::DeviceEnvironment& environment) {
  static_cast<void>(environment);
  return std::make_unique<ScannedKeyboardDevice<logic::hardware::KeyboardBbg, BbgKeyboardTraits>>(spec);
}

}  // namespace ember::bootstrap::devices
