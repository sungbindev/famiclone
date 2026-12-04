/*
 * ------------------------------------------------------------------------
 * 名称：scanned-keyboard-device.hpp
 * 说明：接在输入口上的扫描式键盘设备：写 $4016 选行列，读 $4017 的几位得到键状态；各种键盘共用这一份包装。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：键盘模块要有 write、read、setKey、releaseAll、reset 与 DATA_MASK；
 *       Traits 给出设备类型名与状态读取：TYPE（设备类型名）、state(键盘, 状态名)。
 *       寄存器：scan（写，对应写 $4016）、data（读，对应读 $4017）。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "bootstrap/machines/common/hardware-devices/device-support.hpp"
#include "contracts/hardware/cartridge-hardware.hpp"

namespace ember::bootstrap::devices {

/** 扫描式键盘设备，Keyboard 是键盘模块，Traits 描述这种键盘的设备类型名与状态。 */
template <typename Keyboard, typename Traits>
class ScannedKeyboardDevice final : public contracts::hardware::PortDevice {
 public:
  /**
   * @param spec 设备声明，取键位表。
   * @param keyboard 键盘模块；有扫描写法等配置的键盘由调用方配好后传入。
   */
  explicit ScannedKeyboardDevice(const contracts::hardware::HardwareDevice& spec,
                                 Keyboard keyboard = Keyboard())
      : keyboard_(keyboard), keymap_(spec.keymap) {}

  void reset(bool power) override {
    static_cast<void>(power);
    keyboard_.reset();
  }

  std::uint8_t readRegister(std::string_view name, bool sideEffects) override {
    static_cast<void>(sideEffects);
    if (name == "data") return keyboard_.read();
    unknownRegister(Traits::TYPE, name);
  }

  void writeRegister(std::string_view name, std::uint8_t value) override {
    if (name != "scan") unknownRegister(Traits::TYPE, name);
    keyboard_.write(value);
  }

  [[nodiscard]] std::uint32_t state(std::string_view name) const override {
    return Traits::state(keyboard_, name);
  }

  void write(std::uint16_t address, std::uint8_t value) override {
    if (address == PORT_WRITE_ADDRESS) keyboard_.write(value);
  }

  contracts::hardware::BusRead read(std::uint16_t address) override {
    if (address != PORT_READ_ADDRESS) return contracts::hardware::releaseBus();
    return contracts::hardware::driveBus(keyboard_.read(), Keyboard::DATA_MASK);
  }

  bool setKey(std::string_view code, bool down) override {
    return keyboard_.setKey(keymap_.resolve(code), down);
  }

  void releaseAll() override { keyboard_.releaseAll(); }

 private:
  Keyboard keyboard_;
  KeyMap keymap_;
};

/**
 * 检查键位表里的目标键位都在键盘上。
 *
 * @param spec 设备声明。
 * @return 合格返回空字符串，否则返回说明。
 */
template <typename Keyboard>
std::string checkKeymap(const contracts::hardware::HardwareDevice& spec) {
  Keyboard probe;
  for (const auto& [from, to] : spec.keymap) {
    if (!probe.setKey(to, true)) {
      return "键位表里的 " + from + " 对应的键位 " + to + " 不在这个键盘上";
    }
  }
  return {};
}

}  // namespace ember::bootstrap::devices
