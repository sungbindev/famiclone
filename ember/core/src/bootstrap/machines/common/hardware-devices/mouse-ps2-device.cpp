/*
 * ------------------------------------------------------------------------
 * 名称：mouse-ps2-device.cpp
 * 说明：设备类型 mouse-ps2 的实现，见 mouse-ps2-device.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：鼠标按 CPU 周期计时，周期数由调度器的主时钟换算。
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/mouse-ps2-device.hpp"

#include <cmath>
#include <string_view>

#include "bootstrap/machines/common/hardware-devices/device-support.hpp"
#include "logic/hardware/mouse-ps2/mouse-ps2.hpp"

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

namespace {

constexpr std::string_view TYPE = "mouse-ps2";

/** 位 0：时钟线或数据线的电平。 */
constexpr std::uint8_t LINE_BIT = 0x01;

/** 把界面的按键位换成鼠标模块的按键位。 */
std::uint8_t mouseButtons(std::uint8_t buttons) {
  return static_cast<std::uint8_t>(((buttons & 0x01U) != 0 ? logic::hardware::MousePs2::BUTTON_LEFT : 0) |
                                   ((buttons & 0x02U) != 0 ? logic::hardware::MousePs2::BUTTON_RIGHT : 0) |
                                   ((buttons & 0x04U) != 0 ? logic::hardware::MousePs2::BUTTON_MIDDLE : 0));
}

/** PS/2 鼠标设备。 */
class MousePs2Device final : public hw::PortDevice {
 public:
  MousePs2Device(const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment)
      : scheduler_(*environment.scheduler), cpuClock_(environment.cpuClock), mouse_(boolOption(spec, "xFirst", false)) {}

  void reset(bool power) override {
    static_cast<void>(power);
    mouse_.reset();
  }

  std::uint8_t readRegister(std::string_view name, bool sideEffects) override {
    static_cast<void>(sideEffects);
    unknownRegister(TYPE, name);
  }

  void writeRegister(std::string_view name, std::uint8_t value) override {
    static_cast<void>(value);
    unknownRegister(TYPE, name);
  }

  [[nodiscard]] std::uint32_t state(std::string_view name) const override { unknownRegister(TYPE, name); }

  void write(std::uint16_t address, std::uint8_t value) override {
    if (address == PORT_WRITE_ADDRESS) mouse_.write(value, cycles());
  }

  hw::BusRead read(std::uint16_t address) override {
    if (address != PORT_READ_ADDRESS) return hw::releaseBus();
    return mouse_.read(cycles()) ? hw::driveBus(LINE_BIT, LINE_BIT) : hw::releaseBus();
  }

  bool mouse(const hw::MouseInput& input) override {
    if (input.kind != hw::MouseKind::Move && input.kind != hw::MouseKind::Down && input.kind != hw::MouseKind::Up) return false;
    mouse_.move(static_cast<int>(std::lround(input.dx)), static_cast<int>(std::lround(input.dy)), mouseButtons(input.buttons), cycles());
    return true;
  }

 private:
  /** 现在的 CPU 周期数。 */
  [[nodiscard]] std::uint64_t cycles() const { return static_cast<std::uint64_t>(cpuClock_.toCycles(scheduler_.now())); }

  hw::Scheduler& scheduler_;
  hw::ClockDomain cpuClock_;
  logic::hardware::MousePs2 mouse_;
};

}  // namespace

/** 核对选项名与类型。 */
std::string checkMousePs2(const hw::HardwareDevice& spec) {
  if (const std::string problem = checkOptionNames(spec, {"xFirst"}); !problem.empty()) return problem;
  return checkOptionType<bool>(spec, "xFirst", "布尔值");
}

/** 创建 PS/2 鼠标设备。 */
std::unique_ptr<hw::PortDevice> createMousePs2(const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment) {
  return std::make_unique<MousePs2Device>(spec, environment);
}

}  // namespace ember::bootstrap::devices
