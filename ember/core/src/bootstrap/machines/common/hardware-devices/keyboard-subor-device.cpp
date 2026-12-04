/*
 * ------------------------------------------------------------------------
 * 名称：keyboard-subor-device.cpp
 * 说明：设备类型 keyboard-subor 的实现，见 keyboard-subor-device.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/keyboard-subor-device.hpp"

#include <string_view>

#include "bootstrap/machines/common/hardware-devices/scanned-keyboard-device.hpp"
#include "logic/hardware/keyboard-sb97/keyboard-sb97.hpp"

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

namespace {

/** 小霸王键盘的设备类型名与状态。 */
struct SuborKeyboardTraits {
  static constexpr std::string_view TYPE = "keyboard-subor";

  /** 当前扫描位置与是否在前半边。 */
  static std::uint32_t state(const logic::hardware::KeyboardSb97& keyboard, std::string_view name) {
    if (name == "position") return keyboard.position();
    if (name == "firstHalf") return keyboard.firstHalf() ? 1U : 0U;
    unknownRegister(TYPE, name);
  }
};

/** 选项 layout 的文字换成键盘接线，不认识的当作完整键盘。 */
logic::hardware::KeyboardSb97::Layout layoutOf(const hw::HardwareDevice& spec) {
  using Layout = logic::hardware::KeyboardSb97::Layout;
  const std::string layout = textOption(spec, "layout", "full");
  if (layout == "reduced") return Layout::Reduced;
  if (layout == "extended") return Layout::Extended;
  if (layout == "bt686") return Layout::FullAltAtPause;
  return Layout::Full;
}

}  // namespace

/** 核对选项名与取值，再核对键位表。 */
std::string checkKeyboardSubor(const hw::HardwareDevice& spec) {
  if (const std::string problem = checkOptionNames(spec, {"layout", "altAtEnd"}); !problem.empty()) return problem;
  if (const std::string problem = checkOptionType<bool>(spec, "altAtEnd", "布尔值"); !problem.empty()) return problem;
  const std::string layout = textOption(spec, "layout", "full");
  if (layout != "full" && layout != "reduced" && layout != "extended" && layout != "bt686") return "选项 layout 只能是 full、reduced、extended、bt686";
  return checkKeymap<logic::hardware::KeyboardSb97>(spec);
}

/** 创建小霸王键盘设备，按选项配好接线。 */
std::unique_ptr<hw::PortDevice> createKeyboardSubor(const hw::HardwareDevice& spec,
                                                    const hw::DeviceEnvironment& environment) {
  static_cast<void>(environment);
  logic::hardware::KeyboardSb97 keyboard;
  keyboard.setLayout(layoutOf(spec), boolOption(spec, "altAtEnd", false));
  return std::make_unique<ScannedKeyboardDevice<logic::hardware::KeyboardSb97, SuborKeyboardTraits>>(spec, keyboard);
}

}  // namespace ember::bootstrap::devices
