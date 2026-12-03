/*
 * ------------------------------------------------------------------------
 * 名称：hardware-catalog.cpp
 * 说明：组装根：设备目录的实现，见 hardware-catalog.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-catalog.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <stdexcept>
#include <variant>

#include "bootstrap/machines/common/voice-mixer.hpp"
#include "contracts/hardware/interrupt-sink.hpp"
#include "logic/hardware/fdc-upd765/fdc-upd765.hpp"
#include "logic/hardware/keyboard-fc/keyboard-fc.hpp"
#include "logic/hardware/keyboard-sb97/keyboard-sb97.hpp"
#include "logic/hardware/speech-lpc/speech-lpc.hpp"
#include "shared/errors/core-error.hpp"

namespace ember::bootstrap {

namespace hw = contracts::hardware;

namespace {

/** 输入口上读 $4016 与 $4017 的地址。 */
constexpr std::uint16_t PORT_WRITE_ADDRESS = 0x4016;
constexpr std::uint16_t PORT_READ_ADDRESS = 0x4017;

/** 设备选项里的文字，没有写时用 fallback。 */
std::string textOption(const hw::HardwareDevice& spec, const char* key, const char* fallback) {
  const auto found = spec.options.find(key);
  if (found == spec.options.end()) return fallback;
  const auto* text = std::get_if<std::string>(&found->second);
  return text != nullptr ? *text : std::string();
}

/** 设备选项的名字必须在 allowed 里，否则返回说明。 */
std::string checkOptionNames(const hw::HardwareDevice& spec, std::initializer_list<std::string_view> allowed) {
  for (const auto& [name, value] : spec.options) {
    bool known = false;
    for (const std::string_view item : allowed) known = known || item == name;
    if (!known) return "不认识的选项：" + name;
  }
  return {};
}

/** 键位表：宿主上的物理键位名对应到设备自己的键位名，没写的键位照原名。 */
class KeyMap {
 public:
  explicit KeyMap(const std::map<std::string, std::string>& entries) : entries_(entries) {}

  [[nodiscard]] std::string_view resolve(std::string_view code) const {
    const auto found = entries_.find(std::string(code));
    return found == entries_.end() ? code : std::string_view(found->second);
  }

 private:
  std::map<std::string, std::string> entries_;
};

/** 键盘的两个寄存器：scan 对应写 $4016，data 对应读 $4017。 */
[[noreturn]] void unknownRegister(std::string_view device, std::string_view name) { throw std::out_of_range(std::string(device) + " 没有这个寄存器：" + std::string(name)); }

/** 小霸王学习卡的键盘：13 个扫描位置的矩阵，$4016 选扫描位置与半边，$4017 位 1-4 读键。 */
class SuborKeyboardDevice final : public hw::PortDevice {
 public:
  explicit SuborKeyboardDevice(const hw::HardwareDevice& spec) : keymap_(spec.keymap) {}

  void reset(bool power) override {
    static_cast<void>(power);
    keyboard_.reset();
  }
  std::uint8_t readRegister(std::string_view name, bool sideEffects) override {
    static_cast<void>(sideEffects);
    if (name == "data") return keyboard_.read();
    unknownRegister("keyboard-subor", name);
  }
  void writeRegister(std::string_view name, std::uint8_t value) override {
    if (name != "scan") unknownRegister("keyboard-subor", name);
    keyboard_.write(value);
  }
  [[nodiscard]] std::uint32_t state(std::string_view name) const override {
    if (name == "position") return keyboard_.position();
    if (name == "firstHalf") return keyboard_.firstHalf() ? 1U : 0U;
    unknownRegister("keyboard-subor", name);
  }
  void write(std::uint16_t address, std::uint8_t value) override {
    if (address == PORT_WRITE_ADDRESS) keyboard_.write(value);
  }
  hw::BusRead read(std::uint16_t address) override {
    return address == PORT_READ_ADDRESS ? hw::driveBus(keyboard_.read(), logic::hardware::KeyboardSb97::DATA_MASK) : hw::releaseBus();
  }
  bool setKey(std::string_view code, bool down) override { return keyboard_.setKey(keymap_.resolve(code), down); }
  void releaseAll() override { keyboard_.releaseAll(); }

 private:
  logic::hardware::KeyboardSb97 keyboard_;
  KeyMap keymap_;
};

/** Family BASIC 键盘：$4016 选行选列，$4017 位 1-4 读键。 */
class FamilyKeyboardDevice final : public hw::PortDevice {
 public:
  explicit FamilyKeyboardDevice(const hw::HardwareDevice& spec) : keymap_(spec.keymap) {}

  void reset(bool power) override {
    static_cast<void>(power);
    keyboard_.reset();
  }
  std::uint8_t readRegister(std::string_view name, bool sideEffects) override {
    static_cast<void>(sideEffects);
    if (name == "data") return keyboard_.read();
    unknownRegister("keyboard-fc", name);
  }
  void writeRegister(std::string_view name, std::uint8_t value) override {
    if (name != "scan") unknownRegister("keyboard-fc", name);
    keyboard_.write(value);
  }
  [[nodiscard]] std::uint32_t state(std::string_view name) const override {
    if (name == "row") return keyboard_.row();
    unknownRegister("keyboard-fc", name);
  }
  void write(std::uint16_t address, std::uint8_t value) override {
    if (address == PORT_WRITE_ADDRESS) keyboard_.write(value);
  }
  hw::BusRead read(std::uint16_t address) override {
    return address == PORT_READ_ADDRESS ? hw::driveBus(keyboard_.read(), logic::hardware::KeyboardFc::DATA_MASK) : hw::releaseBus();
  }
  bool setKey(std::string_view code, bool down) override { return keyboard_.setKey(keymap_.resolve(code), down); }
  void releaseAll() override { keyboard_.releaseAll(); }

 private:
  logic::hardware::KeyboardFc keyboard_;
  KeyMap keymap_;
};

logic::hardware::SpeechLpc::Variant speechVariant(const std::string& name) {
  using Variant = logic::hardware::SpeechLpc::Variant;
  if (name == "subor") return Variant::Subor;
  if (name == "bbg") return Variant::Bbg;
  if (name == "bung") return Variant::Bung;
  return Variant::Yuxing;
}

/**
 * 语音芯片：寄存器 status（读芯片状态）、ready（读，位 6 为 1 表示还能收数据）、data（写一个码流字节）、nibble（写半个字节，低半在先）、
 * pe（写：$5x 送一个半字节，低半在先，凑满两个成一个字节送入，其他值复位芯片）、reset（写任意值复位芯片）。
 */
class SpeechDevice final : public hw::CartridgeDevice {
 public:
  SpeechDevice(const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment)
      : scheduler_(*environment.scheduler), speech_(*environment.scheduler, environment.masterClockHz, speechVariant(textOption(spec, "variant", "yuxing"))) {
    speech_.onLevel = [this](double level) { mixer_.note(scheduler_.now(), level); };
  }

  void reset(bool power) override {
    speech_.reset(power);
    mixer_.reset();
    partial_ = 0;
    highHalf_ = false;
  }
  std::uint8_t readRegister(std::string_view name, bool sideEffects) override {
    if (name == "status") return sideEffects ? speech_.read(0).value : speech_.peek(0).value;
    if (name == "ready") return (speech_.peek(0).value & 0x80U) == 0 ? 0x40 : 0x00;
    unknownRegister("speech-lpc", name);
  }
  void writeRegister(std::string_view name, std::uint8_t value) override {
    if (name == "data") {
      speech_.write(0, value);
    } else if (name == "nibble") {
      speech_.writeNibble(value);
    } else if (name == "pe") {
      if ((value & 0xF0U) == 0x50U) {
        if (highHalf_) speech_.write(0, static_cast<std::uint8_t>(partial_ | ((value & 0x0FU) << 4)));
        else partial_ = static_cast<std::uint8_t>(value & 0x0FU);
        highHalf_ = !highHalf_;
      } else {
        resetStream();
      }
    } else if (name == "reset") {
      resetStream();
    } else {
      unknownRegister("speech-lpc", name);
    }
  }
  [[nodiscard]] std::uint32_t state(std::string_view name) const override {
    if (name == "ended") return speech_.ended() ? 1U : 0U;
    if (name == "pending") return static_cast<std::uint32_t>(speech_.pendingBytes());
    if (name == "playing") return speech_.playing() ? 1U : 0U;
    unknownRegister("speech-lpc", name);
  }
  void mixAudio(std::vector<float>& samples) override { mixer_.mixInto(samples, scheduler_.now()); }

 private:
  void resetStream() {
    speech_.reset(false);
    partial_ = 0;
    highHalf_ = false;
  }

  hw::Scheduler& scheduler_;
  logic::hardware::SpeechLpc speech_;
  VoiceMixer mixer_;
  std::uint8_t partial_{0};
  bool highHalf_{false};
};

/** 软驱控制器请求中断时把事件 irq 交给监听者（卡带的脚本），不直接接 CPU：程序查询状态位，需要中断的卡带由脚本经 ctx.irq 自己拉低 IRQ。 */
class EventInterrupts final : public hw::InterruptSink {
 public:
  void raise(std::uint8_t /*sourceMask*/) override {
    if (listener) listener("irq");
  }
  std::function<void(std::string_view)> listener;
};

/** 控制器请求中断时用的来源位（中断不接 CPU，只为满足模块的接口）。 */
constexpr std::uint8_t FDC_INTERRUPT_SOURCE = 0x08;
/** 控制器每走一步的主时钟周期数（主时钟 26,601,712 Hz 时为 64）与查询一次状态的步数。 */
constexpr double FDC_STEP_TICKS_AT_REFERENCE = 64.0;
constexpr double FDC_REFERENCE_CLOCK_HZ = 26'601'712.0;
constexpr unsigned FDC_POLL_STEPS = 91;

/** 控制器寄存器名 r0 到 r7 对应的寄存器号；不是这种名字返回 -1。 */
int fdcRegisterNumber(std::string_view name) {
  if (name.size() == 2 && name[0] == 'r' && name[1] >= '0' && name[1] <= '7') return name[1] - '0';
  return -1;
}

/**
 * 软驱控制器（接软驱 A）：寄存器 r0 到 r7 就是控制器的寄存器号（0 状态 A、2 数字输出、3 磁带驱动、4 主状态、5 数据、7 数据率与盘片更换），
 * 读写都带副作用，peek 不改变状态；状态 irq、dmaRequest、motor、inserted、cylinder。盘片留在驱动器里，主机之间共用。
 */
class FdcDevice final : public hw::CartridgeDevice {
 public:
  explicit FdcDevice(const hw::DeviceEnvironment& environment)
      : bay_(requireBay(environment)),
        fdc_(*environment.scheduler, interrupts_, FDC_INTERRUPT_SOURCE, stepTicks(environment.masterClockHz), FDC_POLL_STEPS) {
    fdc_.attachDrive(0, &bay_.drive());
    bay_.attach(this);
  }
  ~FdcDevice() override { bay_.detach(this); }

  FdcDevice(const FdcDevice&) = delete;
  FdcDevice& operator=(const FdcDevice&) = delete;

  void reset(bool power) override { fdc_.reset(power); }
  std::uint8_t readRegister(std::string_view name, bool sideEffects) override {
    const auto number = static_cast<unsigned>(registerNumber(name));
    return sideEffects ? fdc_.readRegister(number) : fdc_.peekRegister(number);
  }
  void writeRegister(std::string_view name, std::uint8_t value) override { fdc_.writeRegister(static_cast<unsigned>(registerNumber(name)), value); }
  [[nodiscard]] std::uint32_t state(std::string_view name) const override {
    if (name == "irq") return fdc_.irqRaised() ? 1U : 0U;
    if (name == "dmaRequest") return fdc_.dmaRequest() ? 1U : 0U;
    if (name == "motor") return bay_.drive().motorRunning() ? 1U : 0U;
    if (name == "inserted") return bay_.drive().inserted() ? 1U : 0U;
    if (name == "cylinder") return bay_.drive().cylinder();
    unknownRegister("fdc-upd765", name);
  }
  void setEventListener(std::function<void(std::string_view)> listener) override { interrupts_.listener = std::move(listener); }

 private:
  static hw::FloppyBay& requireBay(const hw::DeviceEnvironment& environment) {
    if (environment.floppy == nullptr) throw shared::CoreError(hw::ERROR_FLOPPY_UNAVAILABLE, "这台主机没有软驱，不能创建软驱控制器");
    return *environment.floppy;
  }

  static hw::MasterTime stepTicks(double masterClockHz) {
    return std::max<hw::MasterTime>(1, static_cast<hw::MasterTime>(std::llround(FDC_STEP_TICKS_AT_REFERENCE * masterClockHz / FDC_REFERENCE_CLOCK_HZ)));
  }

  static int registerNumber(std::string_view name) {
    const int number = fdcRegisterNumber(name);
    if (number < 0) unknownRegister("fdc-upd765", name);
    return number;
  }

  hw::FloppyBay& bay_;
  EventInterrupts interrupts_;
  logic::hardware::FdcUpd765 fdc_;
};

bool isPortType(std::string_view type) { return type == "keyboard-subor" || type == "keyboard-fc"; }

bool isBusType(std::string_view type) { return type == "speech-lpc" || type == "fdc-upd765"; }

/** 键位表里的目标键位必须是键盘上有的键位。 */
template <typename Keyboard>
std::string checkKeymap(const hw::HardwareDevice& spec) {
  Keyboard probe;
  for (const auto& [from, to] : spec.keymap) {
    if (!probe.setKey(to, true)) return "键位表里的 " + from + " 对应的键位 " + to + " 不在这个键盘上";
  }
  return {};
}

}  // namespace

bool StandardHardwareCatalog::knows(hw::DeviceRole role, std::string_view type) const { return role == hw::DeviceRole::Port ? isPortType(type) : isBusType(type); }

std::string StandardHardwareCatalog::check(hw::DeviceRole role, const hw::HardwareDevice& spec) const {
  if (role == hw::DeviceRole::Port) {
    if (const std::string problem = checkOptionNames(spec, {}); !problem.empty()) return problem;
    return spec.type == "keyboard-subor" ? checkKeymap<logic::hardware::KeyboardSb97>(spec) : checkKeymap<logic::hardware::KeyboardFc>(spec);
  }
  if (spec.type == "fdc-upd765") {
    if (const std::string problem = checkOptionNames(spec, {}); !problem.empty()) return problem;
    for (const hw::RegisterRoute& route : spec.routes) {
      if (!route.read.empty() && fdcRegisterNumber(route.read) < 0) return "读寄存器只能是 r0 到 r7：" + route.read;
      if (!route.write.empty() && fdcRegisterNumber(route.write) < 0) return "写寄存器只能是 r0 到 r7：" + route.write;
    }
    return {};
  }
  if (const std::string problem = checkOptionNames(spec, {"variant"}); !problem.empty()) return problem;
  const std::string variant = textOption(spec, "variant", "yuxing");
  if (variant != "subor" && variant != "bbg" && variant != "yuxing" && variant != "bung") return "选项 variant 只能是 subor、bbg、yuxing、bung";
  for (const hw::RegisterRoute& route : spec.routes) {
    if (!route.read.empty() && route.read != "status" && route.read != "ready") return "读寄存器只能是 status、ready：" + route.read;
    if (!route.write.empty() && route.write != "data" && route.write != "nibble" && route.write != "pe" && route.write != "reset") return "写寄存器只能是 data、nibble、pe、reset：" + route.write;
  }
  return {};
}

std::unique_ptr<hw::PortDevice> StandardHardwareCatalog::createPort(const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment) const {
  static_cast<void>(environment);
  if (spec.type == "keyboard-subor") return std::make_unique<SuborKeyboardDevice>(spec);
  if (spec.type == "keyboard-fc") return std::make_unique<FamilyKeyboardDevice>(spec);
  throw shared::CoreError(hw::ERROR_DEVICE_UNKNOWN, "没有这种输入口设备：" + spec.type);
}

std::unique_ptr<hw::CartridgeDevice> StandardHardwareCatalog::createBus(const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment) const {
  if (spec.type == "speech-lpc") return std::make_unique<SpeechDevice>(spec, environment);
  if (spec.type == "fdc-upd765") return std::make_unique<FdcDevice>(environment);
  throw shared::CoreError(hw::ERROR_DEVICE_UNKNOWN, "没有这种卡带地址范围内的设备：" + spec.type);
}

}  // namespace ember::bootstrap
