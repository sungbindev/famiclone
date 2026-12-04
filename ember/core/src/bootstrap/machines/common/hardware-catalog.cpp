/*
 * ------------------------------------------------------------------------
 * 名称：hardware-catalog.cpp
 * 说明：组装根：设备目录的实现，按类型名在两张登记表里查找设备，见 hardware-catalog.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：增加设备时写好设备的检查与创建函数，在对应的登记表里加一行，不改下面的查找流程。
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-catalog.hpp"

#include <algorithm>
#include <iterator>

#include "bootstrap/machines/common/hardware-devices/fdc-upd765-device.hpp"
#include "bootstrap/machines/common/hardware-devices/keyboard-bbg-device.hpp"
#include "bootstrap/machines/common/hardware-devices/keyboard-fc-device.hpp"
#include "bootstrap/machines/common/hardware-devices/keyboard-subor-device.hpp"
#include "bootstrap/machines/common/hardware-devices/keyboard-xt-device.hpp"
#include "bootstrap/machines/common/hardware-devices/keyboard-zecheng-device.hpp"
#include "bootstrap/machines/common/hardware-devices/mouse-ps2-device.hpp"
#include "bootstrap/machines/common/hardware-devices/mouse-subor24-device.hpp"
#include "bootstrap/machines/common/hardware-devices/printer-parallel-device.hpp"
#include "bootstrap/machines/common/hardware-devices/printer-status-line-device.hpp"
#include "bootstrap/machines/common/hardware-devices/speech-lpc-device.hpp"
#include "shared/errors/core-error.hpp"

namespace ember::bootstrap {

namespace hw = contracts::hardware;

namespace {

/* 输入口设备的登记表项：类型名、声明检查、创建。 */
struct PortEntry {
  std::string_view type;
  std::string (*check)(const hw::HardwareDevice&);
  std::unique_ptr<hw::PortDevice> (*create)(const hw::HardwareDevice&,
                                            const hw::DeviceEnvironment&);
};

/* 卡带地址范围内的设备的登记表项：类型名、声明检查、创建。 */
struct BusEntry {
  std::string_view type;
  std::string (*check)(const hw::HardwareDevice&);
  std::unique_ptr<hw::CartridgeDevice> (*create)(const hw::HardwareDevice&,
                                                 const hw::DeviceEnvironment&);
};

/* 输入口设备登记表。 */
constexpr PortEntry PORT_ENTRIES[] = {
    {"keyboard-subor", devices::checkKeyboardSubor, devices::createKeyboardSubor},
    {"keyboard-bbg", devices::checkKeyboardBbg, devices::createKeyboardBbg},
    {"keyboard-fc", devices::checkKeyboardFc, devices::createKeyboardFc},
    {"keyboard-zecheng", devices::checkKeyboardZecheng, devices::createKeyboardZecheng},
    {"keyboard-xt", devices::checkKeyboardXt, devices::createKeyboardXt},
    {"mouse-subor24", devices::checkMouseSubor24, devices::createMouseSubor24},
    {"mouse-ps2", devices::checkMousePs2, devices::createMousePs2},
    {"printer-status-line", devices::checkPrinterStatusLine, devices::createPrinterStatusLine},
};

/* 卡带地址范围内的设备登记表。 */
constexpr BusEntry BUS_ENTRIES[] = {
    {"speech-lpc", devices::checkSpeechLpc, devices::createSpeechLpc},
    {"fdc-upd765", devices::checkFdcUpd765, devices::createFdcUpd765},
    {"printer-parallel", devices::checkPrinterParallel, devices::createPrinterParallel},
};

/** 在登记表里按类型名查找，没有返回 nullptr。 */
template <typename Entry, std::size_t Count>
const Entry* findEntry(const Entry (&entries)[Count], std::string_view type) {
  const auto found = std::find_if(std::begin(entries), std::end(entries),
                                  [&](const Entry& entry) { return entry.type == type; });
  return found == std::end(entries) ? nullptr : &*found;
}

}  // namespace

bool StandardHardwareCatalog::knows(hw::DeviceRole role, std::string_view type) const {
  return role == hw::DeviceRole::Port ? findEntry(PORT_ENTRIES, type) != nullptr
                                      : findEntry(BUS_ENTRIES, type) != nullptr;
}

std::string StandardHardwareCatalog::check(hw::DeviceRole role,
                                           const hw::HardwareDevice& spec) const {
  if (role == hw::DeviceRole::Port) {
    const PortEntry* entry = findEntry(PORT_ENTRIES, spec.type);
    return entry != nullptr ? entry->check(spec) : "没有这种输入口设备：" + spec.type;
  }
  const BusEntry* entry = findEntry(BUS_ENTRIES, spec.type);
  return entry != nullptr ? entry->check(spec) : "没有这种卡带地址范围内的设备：" + spec.type;
}

std::unique_ptr<hw::PortDevice> StandardHardwareCatalog::createPort(
    const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment) const {
  const PortEntry* entry = findEntry(PORT_ENTRIES, spec.type);
  if (entry == nullptr) {
    throw shared::CoreError(hw::ERROR_DEVICE_UNKNOWN, "没有这种输入口设备：" + spec.type);
  }
  return entry->create(spec, environment);
}

std::unique_ptr<hw::CartridgeDevice> StandardHardwareCatalog::createBus(
    const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment) const {
  const BusEntry* entry = findEntry(BUS_ENTRIES, spec.type);
  if (entry == nullptr) {
    throw shared::CoreError(hw::ERROR_DEVICE_UNKNOWN,
                            "没有这种卡带地址范围内的设备：" + spec.type);
  }
  return entry->create(spec, environment);
}

}  // namespace ember::bootstrap
