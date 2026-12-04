/*
 * ------------------------------------------------------------------------
 * 名称：printer-status-line-device.cpp
 * 说明：设备类型 printer-status-line 的实现，见 printer-status-line-device.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/printer-status-line-device.hpp"

#include <string_view>

#include "bootstrap/machines/common/hardware-devices/device-support.hpp"

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

namespace {

constexpr std::string_view TYPE = "printer-status-line";

/** 一根状态线。 */
enum class Signal : std::uint8_t { BusyN, Ack, PaperOut, Select, Error };

/** 选项 signal 的文字对应的状态线；不认识返回 false。 */
bool parseSignal(const std::string& name, Signal& signal) {
  if (name == "busyN") signal = Signal::BusyN;
  else if (name == "ack") signal = Signal::Ack;
  else if (name == "paperOut") signal = Signal::PaperOut;
  else if (name == "select") signal = Signal::Select;
  else if (name == "error") signal = Signal::Error;
  else return false;
  return true;
}

/** 状态线现在的电平。 */
bool level(const hw::ParallelPort& port, Signal signal) {
  switch (signal) {
    case Signal::BusyN: return port.busyN();
    case Signal::Ack: return port.ack();
    case Signal::PaperOut: return port.paperOut();
    case Signal::Select: return port.select();
    case Signal::Error: return port.error();
  }
  return false;
}

/** 把一根状态线接到输入口某一位上的设备。 */
class PrinterStatusLineDevice final : public hw::PortDevice {
 public:
  PrinterStatusLineDevice(const hw::HardwareDevice& spec, const hw::ParallelPort& port)
      : port_(port),
        address_(intOption(spec, "address", PORT_WRITE_ADDRESS) == PORT_READ_ADDRESS ? PORT_READ_ADDRESS : PORT_WRITE_ADDRESS),
        mask_(static_cast<std::uint8_t>(1U << intOption(spec, "bit", 0))),
        invert_(boolOption(spec, "invert", false)) {
    parseSignal(textOption(spec, "signal", "busyN"), signal_);
  }

  void reset(bool power) override { static_cast<void>(power); }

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
    static_cast<void>(address);
    static_cast<void>(value);
  }

  hw::BusRead read(std::uint16_t address) override {
    if (address != address_) return hw::releaseBus();
    return (level(port_, signal_) != invert_) ? hw::driveBus(mask_, mask_) : hw::releaseBus();
  }

 private:
  const hw::ParallelPort& port_;
  std::uint16_t address_;
  std::uint8_t mask_;
  bool invert_;
  Signal signal_{Signal::BusyN};
};

}  // namespace

/** 核对选项名、类型与取值。 */
std::string checkPrinterStatusLine(const hw::HardwareDevice& spec) {
  if (const std::string problem = checkOptionNames(spec, {"address", "bit", "signal", "invert"}); !problem.empty()) return problem;
  if (const std::string problem = checkOptionType<std::int64_t>(spec, "address", "整数"); !problem.empty()) return problem;
  if (const std::string problem = checkOptionType<std::int64_t>(spec, "bit", "整数"); !problem.empty()) return problem;
  if (const std::string problem = checkOptionType<std::string>(spec, "signal", "文字"); !problem.empty()) return problem;
  if (const std::string problem = checkOptionType<bool>(spec, "invert", "布尔值"); !problem.empty()) return problem;
  const std::int64_t address = intOption(spec, "address", PORT_WRITE_ADDRESS);
  if (address != PORT_WRITE_ADDRESS && address != PORT_READ_ADDRESS) return "选项 address 只能是 4022（$4016）或 4023（$4017）";
  const std::int64_t bit = intOption(spec, "bit", 0);
  if (bit < 0 || bit > 7) return "选项 bit 只能是 0 到 7";
  Signal signal = Signal::BusyN;
  if (!parseSignal(textOption(spec, "signal", "busyN"), signal)) return "选项 signal 只能是 busyN、ack、paperOut、select、error";
  return {};
}

/** 创建状态线设备。 */
std::unique_ptr<hw::PortDevice> createPrinterStatusLine(const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment) {
  return std::make_unique<PrinterStatusLineDevice>(spec, *environment.printer);
}

}  // namespace ember::bootstrap::devices
