/*
 * ------------------------------------------------------------------------
 * 名称：speech-lpc-device.cpp
 * 说明：设备类型 speech-lpc 的实现，见 speech-lpc-device.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/speech-lpc-device.hpp"

#include <string_view>

#include "bootstrap/machines/common/hardware-devices/device-support.hpp"
#include "bootstrap/machines/common/voice-mixer.hpp"
#include "logic/hardware/speech-lpc/speech-lpc.hpp"

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

namespace {

constexpr std::string_view TYPE = "speech-lpc";

/** 选项 variant 的文字换成芯片的接线变体，不认识的当作裕兴。 */
logic::hardware::SpeechLpc::Variant speechVariant(const std::string& name) {
  using Variant = logic::hardware::SpeechLpc::Variant;
  if (name == "subor") return Variant::Subor;
  if (name == "bbg") return Variant::Bbg;
  if (name == "bung") return Variant::Bung;
  return Variant::Yuxing;
}

/** 语音芯片设备：把芯片的寄存器按名字公开，输出电平经混音器并入机器的声音。 */
class SpeechDevice final : public hw::CartridgeDevice {
 public:
  SpeechDevice(const hw::HardwareDevice& spec, const hw::DeviceEnvironment& environment)
      : scheduler_(*environment.scheduler),
        speech_(*environment.scheduler, environment.masterClockHz,
                speechVariant(textOption(spec, "variant", "yuxing"))) {
    speech_.onLevel = [this](double level) { mixer_.note(scheduler_.now(), level); };
  }

  void reset(bool power) override {
    speech_.reset(power);
    mixer_.reset();
  }

  std::uint8_t readRegister(std::string_view name, bool sideEffects) override {
    if (name == "status") return sideEffects ? speech_.read(0).value : speech_.peek(0).value;
    if (name == "ready") return (speech_.peek(0).value & 0x80U) == 0 ? 0x40 : 0x00;
    unknownRegister(TYPE, name);
  }

  void writeRegister(std::string_view name, std::uint8_t value) override {
    if (name == "data") {
      speech_.write(0, value);
    } else if (name == "nibble") {
      speech_.writeNibble(value);
    } else if (name == "pe") {
      speech_.writeNibbleCommand(value);
    } else if (name == "yuxing") {
      speech_.writeScrambledCommand(value);
    } else if (name == "reset") {
      speech_.reset(false);
    } else {
      unknownRegister(TYPE, name);
    }
  }

  [[nodiscard]] std::uint32_t state(std::string_view name) const override {
    if (name == "ended") return speech_.ended() ? 1U : 0U;
    if (name == "pending") return static_cast<std::uint32_t>(speech_.pendingBytes());
    if (name == "playing") return speech_.playing() ? 1U : 0U;
    unknownRegister(TYPE, name);
  }

  void mixAudio(std::vector<float>& samples) override { mixer_.mixInto(samples, scheduler_.now()); }

 private:
  hw::Scheduler& scheduler_;
  logic::hardware::SpeechLpc speech_;
  VoiceMixer mixer_;
};

}  // namespace

/** 先核对选项，再核对路由里读写的寄存器名。 */
std::string checkSpeechLpc(const hw::HardwareDevice& spec) {
  if (const std::string problem = checkOptionNames(spec, {"variant"}); !problem.empty()) {
    return problem;
  }
  const std::string variant = textOption(spec, "variant", "yuxing");
  if (variant != "subor" && variant != "bbg" && variant != "yuxing" && variant != "bung") {
    return "选项 variant 只能是 subor、bbg、yuxing、bung";
  }
  for (const hw::RegisterRoute& route : spec.routes) {
    if (!route.read.empty() && route.read != "status" && route.read != "ready") {
      return "读寄存器只能是 status、ready：" + route.read;
    }
    if (!route.write.empty() && route.write != "data" && route.write != "nibble" &&
        route.write != "pe" && route.write != "yuxing" && route.write != "reset") {
      return "写寄存器只能是 data、nibble、pe、yuxing、reset：" + route.write;
    }
  }
  return {};
}

/** 创建语音芯片设备。 */
std::unique_ptr<hw::CartridgeDevice> createSpeechLpc(const hw::HardwareDevice& spec,
                                                     const hw::DeviceEnvironment& environment) {
  return std::make_unique<SpeechDevice>(spec, environment);
}

}  // namespace ember::bootstrap::devices
