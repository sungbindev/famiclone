/*
 * ------------------------------------------------------------------------
 * 名称：input-port.cpp
 * 说明：$4016-$4017 输入口的实现，见 input-port.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "bootstrap/hardware/input-port.hpp"

namespace ember::bootstrap::hardware {

namespace hw = contracts::hardware;

namespace {

/** $4016 与 $4017 只差最低位，用它选接线。 */
constexpr std::uint16_t PORT_SELECT_BIT = 0x0001;

}  /* namespace */

InputPort::InputPort(hw::BusDevice& padApu, std::array<InputPortWiring, 2> wiring)
    : padApu_(padApu), wiring_(wiring) {}

/** 先取手柄口接到的位与固定位，再按顺序叠加各信号源。 */
hw::BusRead InputPort::read(std::uint16_t address) {
  const InputPortWiring& wiring = wiring_[address & PORT_SELECT_BIT];
  const hw::BusRead pad = padApu_.read(address);
  std::uint8_t value = static_cast<std::uint8_t>((pad.value & wiring.padMask) | wiring.fixedValue);
  std::uint8_t driven = static_cast<std::uint8_t>((pad.drivenMask & wiring.padMask) | wiring.fixedMask);
  for (const InputPortLayer& layer : layers_) {
    const hw::BusRead signal = layer.device->read(address);
    if (signal.drivenMask == 0) continue;
    const auto bits = static_cast<std::uint8_t>(signal.value & signal.drivenMask);
    if (layer.merge == InputMerge::Replace) {
      value = static_cast<std::uint8_t>((value & ~signal.drivenMask) | bits);
    } else {
      value = static_cast<std::uint8_t>(value | bits);
    }
    driven = static_cast<std::uint8_t>(driven | signal.drivenMask);
  }
  return hw::BusRead{value, driven};
}

void InputPort::write(std::uint16_t address, std::uint8_t value) {
  padApu_.write(address, value);
  for (const InputPortLayer& layer : layers_) layer.device->write(address, value);
}

}  /* namespace ember::bootstrap::hardware */
