/*
 * ------------------------------------------------------------------------
 * 名称：fdc-upd765-device.cpp
 * 说明：设备类型 fdc-upd765 的实现，见 fdc-upd765-device.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：控制器的中断不接 CPU：请求中断时只把事件 irq 交给监听者（卡带的脚本）。
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/fdc-upd765-device.hpp"

#include <functional>
#include <string_view>
#include <utility>

#include "bootstrap/machines/common/hardware-devices/device-support.hpp"
#include "bootstrap/machines/common/peripheral-timing.hpp"
#include "contracts/hardware/interrupt-sink.hpp"
#include "logic/hardware/fdc-upd765/fdc-upd765.hpp"
#include "shared/errors/core-error.hpp"

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

namespace {

constexpr std::string_view TYPE = "fdc-upd765";

/** 控制器请求中断时把事件 irq 交给监听者，不直接接 CPU。 */
class EventInterrupts final : public hw::InterruptSink {
 public:
  void raise(std::uint8_t /*sourceMask*/) override {
    if (listener) listener("irq");
  }

  std::function<void(std::string_view)> listener;
};

/** 寄存器名 r0 到 r7 对应的寄存器号；不是这种名字返回 -1。 */
int registerNumber(std::string_view name) {
  if (name.size() == 2 && name[0] == 'r' && name[1] >= '0' && name[1] <= '7') return name[1] - '0';
  return -1;
}

/** 寄存器名对应的寄存器号，名字不合格时抛出 std::out_of_range。 */
unsigned requireRegisterNumber(std::string_view name) {
  const int number = registerNumber(name);
  if (number < 0) unknownRegister(TYPE, name);
  return static_cast<unsigned>(number);
}

/** 软驱控制器设备：盘片留在驱动器里，主机之间共用；读写带副作用，peek 不改变状态。 */
class FdcDevice final : public hw::CartridgeDevice {
 public:
  explicit FdcDevice(const hw::DeviceEnvironment& environment)
      : bay_(requireBay(environment)),
        fdc_(*environment.scheduler, interrupts_, FDC_INTERRUPT_SOURCE,
             fdcStepTicks(environment.masterClockHz), FDC_POLL_STEPS) {
    fdc_.attachDrive(0, &bay_.drive());
    bay_.attach(this);
  }

  ~FdcDevice() override { bay_.detach(this); }

  FdcDevice(const FdcDevice&) = delete;
  FdcDevice& operator=(const FdcDevice&) = delete;

  void reset(bool power) override { fdc_.reset(power); }

  std::uint8_t readRegister(std::string_view name, bool sideEffects) override {
    const unsigned number = requireRegisterNumber(name);
    return sideEffects ? fdc_.readRegister(number) : fdc_.peekRegister(number);
  }

  void writeRegister(std::string_view name, std::uint8_t value) override {
    fdc_.writeRegister(requireRegisterNumber(name), value);
  }

  [[nodiscard]] std::uint32_t state(std::string_view name) const override {
    if (name == "irq") return fdc_.irqRaised() ? 1U : 0U;
    if (name == "dmaRequest") return fdc_.dmaRequest() ? 1U : 0U;
    if (name == "motor") return bay_.drive().motorRunning() ? 1U : 0U;
    if (name == "inserted") return bay_.drive().inserted() ? 1U : 0U;
    if (name == "cylinder") return bay_.drive().cylinder();
    unknownRegister(TYPE, name);
  }

  void setEventListener(std::function<void(std::string_view)> listener) override {
    interrupts_.listener = std::move(listener);
  }

 private:
  /** 主机没有软驱时抛出 hardware.floppyUnavailable。 */
  static hw::FloppyBay& requireBay(const hw::DeviceEnvironment& environment) {
    if (environment.floppy == nullptr) {
      throw shared::CoreError(hw::ERROR_FLOPPY_UNAVAILABLE, "这台主机没有软驱，不能创建软驱控制器");
    }
    return *environment.floppy;
  }

  hw::FloppyBay& bay_;
  EventInterrupts interrupts_;
  logic::hardware::FdcUpd765 fdc_;
};

}  // namespace

/** 没有选项，只核对路由里读写的寄存器名。 */
std::string checkFdcUpd765(const hw::HardwareDevice& spec) {
  if (const std::string problem = checkOptionNames(spec, {}); !problem.empty()) return problem;
  for (const hw::RegisterRoute& route : spec.routes) {
    if (!route.read.empty() && registerNumber(route.read) < 0) {
      return "读寄存器只能是 r0 到 r7：" + route.read;
    }
    if (!route.write.empty() && registerNumber(route.write) < 0) {
      return "写寄存器只能是 r0 到 r7：" + route.write;
    }
  }
  return {};
}

/** 创建软驱控制器设备。 */
std::unique_ptr<hw::CartridgeDevice> createFdcUpd765(const hw::HardwareDevice& spec,
                                                     const hw::DeviceEnvironment& environment) {
  static_cast<void>(spec);
  return std::make_unique<FdcDevice>(environment);
}

}  // namespace ember::bootstrap::devices
