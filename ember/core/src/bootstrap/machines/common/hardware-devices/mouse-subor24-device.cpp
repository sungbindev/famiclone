/*
 * ------------------------------------------------------------------------
 * 名称：mouse-subor24-device.cpp
 * 说明：设备类型 mouse-subor24 的实现，见 mouse-subor24-device.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：包里是 1 的位把位 0 驱动为 1，是 0 的位不驱动，使鼠标与手柄口的位 0 按线或叠加。
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/mouse-subor24-device.hpp"

#include <cmath>
#include <string_view>

#include "bootstrap/machines/common/hardware-devices/device-support.hpp"
#include "logic/hardware/mouse-subor24/mouse-subor24.hpp"

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

namespace {

constexpr std::string_view TYPE = "mouse-subor24";

/** 位 0：包的数据位。 */
constexpr std::uint8_t DATA_BIT = 0x01;

/** 把界面的按键位换成鼠标模块的按键位。 */
std::uint8_t mouseButtons(std::uint8_t buttons) {
  return static_cast<std::uint8_t>(((buttons & 0x01U) != 0 ? logic::hardware::MouseSubor24::BUTTON_LEFT : 0) |
                                   ((buttons & 0x02U) != 0 ? logic::hardware::MouseSubor24::BUTTON_RIGHT : 0));
}

/** 24 位串口鼠标设备。 */
class MouseSubor24Device final : public hw::PortDevice {
 public:
  explicit MouseSubor24Device(const hw::HardwareDevice& spec)
      : mouse_(boolOption(spec, "invertCounts", false)),
        readAddress_(intOption(spec, "port", 1) == 2 ? PORT_READ_ADDRESS : PORT_WRITE_ADDRESS) {}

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

  [[nodiscard]] std::uint32_t state(std::string_view name) const override {
    if (name == "shifting") return mouse_.shifting() ? 1U : 0U;
    unknownRegister(TYPE, name);
  }

  void write(std::uint16_t address, std::uint8_t value) override {
    if (address == PORT_WRITE_ADDRESS) mouse_.write(value);
  }

  hw::BusRead read(std::uint16_t address) override {
    if (address != readAddress_ || !mouse_.shifting()) return hw::releaseBus();
    return mouse_.read() ? hw::driveBus(DATA_BIT, DATA_BIT) : hw::releaseBus();
  }

  bool mouse(const hw::MouseInput& input) override {
    if (input.kind != hw::MouseKind::Move && input.kind != hw::MouseKind::Down && input.kind != hw::MouseKind::Up) return false;
    mouse_.move(static_cast<int>(std::lround(input.dx)), static_cast<int>(std::lround(input.dy)), mouseButtons(input.buttons));
    return true;
  }

 private:
  logic::hardware::MouseSubor24 mouse_;
  std::uint16_t readAddress_;
};

}  // namespace

/** 先核对选项名与类型，再核对 port 的取值。 */
std::string checkMouseSubor24(const hw::HardwareDevice& spec) {
  if (const std::string problem = checkOptionNames(spec, {"invertCounts", "port"}); !problem.empty()) return problem;
  if (const std::string problem = checkOptionType<bool>(spec, "invertCounts", "布尔值"); !problem.empty()) return problem;
  if (const std::string problem = checkOptionType<std::int64_t>(spec, "port", "整数"); !problem.empty()) return problem;
  const std::int64_t port = intOption(spec, "port", 1);
  if (port != 1 && port != 2) return "选项 port 只能是 1 或 2";
  return {};
}

/** 创建 24 位串口鼠标设备。 */
std::unique_ptr<hw::PortDevice> createMouseSubor24(const hw::HardwareDevice& spec,
                                                   const hw::DeviceEnvironment& environment) {
  static_cast<void>(environment);
  return std::make_unique<MouseSubor24Device>(spec);
}

}  // namespace ember::bootstrap::devices
