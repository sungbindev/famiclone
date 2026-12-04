/*
 * ------------------------------------------------------------------------
 * 名称：cartridge-hardware-test.cpp
 * 说明：卡带声明的硬件的测试：设备目录认得的类型与清单检查、软驱控制器按寄存器名读写并以事件通知中断、键盘的键位表，以及经典 FC 主机按声明改制式、创建设备并按标识交出。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：软驱用真实的驱动器与控制器模块；主机只用 FcMachine，不装卡带。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bootstrap/hardware/hardware-catalog.hpp"
#include "bootstrap/machines/common/floppy-bay.hpp"
#include "bootstrap/machines/fc/fc.hpp"
#include "contracts/hardware/cartridge-device.hpp"
#include "contracts/hardware/cartridge-hardware.hpp"
#include "contracts/hardware/hardware-catalog.hpp"
#include "contracts/hardware/hardware-error.hpp"
#include "contracts/hardware/parallel-port.hpp"
#include "logic/hardware/floppy-drive/standard-floppy-drive.hpp"
#include "logic/hardware/scheduler/master-scheduler.hpp"
#include "shared/errors/core-error.hpp"

namespace {

namespace hw = ember::contracts::hardware;
using ember::bootstrap::FcMachine;
using ember::bootstrap::StandardFloppyBay;
using ember::bootstrap::hardware::StandardHardwareCatalog;
using ember::logic::hardware::MasterScheduler;
using ember::logic::hardware::StandardFloppyDrive;

/** 软驱 A 的主时钟：26,601,712 Hz 时控制器每走一步 64 个主时钟周期。 */
constexpr double FLOPPY_CLOCK_HZ = 26'601'712.0;
constexpr hw::MasterTime FLOPPY_STEP = 64;
/** 设备环境里的每秒帧数（50 Hz 制式）。 */
constexpr double FRAMES_PER_SECOND = 50.0;
/** 没有接打印机的并口。 */
hw::NullParallelPort noPrinter;

hw::HardwareDevice deviceSpec(const std::string& id, const std::string& type) {
  hw::HardwareDevice spec;
  spec.id = id;
  spec.type = type;
  return spec;
}

/** 带路由的卡带地址范围内的设备。 */
hw::HardwareDevice busSpec(const std::string& id, const std::string& type, std::vector<hw::RegisterRoute> routes) {
  hw::HardwareDevice spec = deviceSpec(id, type);
  spec.first = 0x4200;
  spec.last = 0x43FF;
  spec.routes = std::move(routes);
  return spec;
}

/** 软驱 A 与它的接入口。 */
struct Floppy {
  std::shared_ptr<StandardFloppyDrive> drive = std::make_shared<StandardFloppyDrive>();
  StandardFloppyBay bay{drive, nullptr};
};

TEST(HardwareCatalog, KnowsTheRegisteredTypesPerRole) {
  const StandardHardwareCatalog catalog;
  EXPECT_TRUE(catalog.knows(hw::DeviceRole::Port, "keyboard-subor"));
  EXPECT_TRUE(catalog.knows(hw::DeviceRole::Port, "keyboard-fc"));
  EXPECT_TRUE(catalog.knows(hw::DeviceRole::Port, "keyboard-pyramid"));
  EXPECT_FALSE(catalog.knows(hw::DeviceRole::Port, "keyboard-bbg")) << "步步高键盘是 keyboard-subor 的一种键表";
  EXPECT_FALSE(catalog.knows(hw::DeviceRole::Port, "keyboard-zecheng")) << "泽诚键盘是 keyboard-pyramid 的一种协议";
  EXPECT_TRUE(catalog.knows(hw::DeviceRole::Bus, "speech-lpc"));
  EXPECT_TRUE(catalog.knows(hw::DeviceRole::Bus, "fdc-upd765"));
  EXPECT_TRUE(catalog.knows(hw::DeviceRole::Bus, "keyboard-bung"));
  EXPECT_TRUE(catalog.knows(hw::DeviceRole::Bus, "mouse-bung"));
  EXPECT_FALSE(catalog.knows(hw::DeviceRole::Bus, "keyboard-subor")) << "键盘只能接在输入口上";
  EXPECT_FALSE(catalog.knows(hw::DeviceRole::Port, "fdc-upd765")) << "软驱控制器只能接在卡带地址范围内";
  EXPECT_FALSE(catalog.knows(hw::DeviceRole::Bus, "nothing"));
}

TEST(HardwareCatalog, ReportsTheTraitsOfEachType) {
  const StandardHardwareCatalog catalog;
  EXPECT_TRUE(catalog.traits(hw::DeviceRole::Port, "keyboard-xt").keyboard);
  EXPECT_TRUE(catalog.traits(hw::DeviceRole::Port, "mouse-ps2").mouse);
  EXPECT_FALSE(catalog.traits(hw::DeviceRole::Port, "mouse-ps2").keyboard);
  EXPECT_TRUE(catalog.traits(hw::DeviceRole::Port, "printer-status-line").printer);
  EXPECT_TRUE(catalog.traits(hw::DeviceRole::Bus, "printer-parallel").printer);
  EXPECT_TRUE(catalog.traits(hw::DeviceRole::Bus, "keyboard-bung").keyboard);
  EXPECT_TRUE(catalog.traits(hw::DeviceRole::Bus, "mouse-bung").mouse);
  const hw::DeviceTraits fdc = catalog.traits(hw::DeviceRole::Bus, "fdc-upd765");
  EXPECT_FALSE(fdc.keyboard || fdc.mouse || fdc.printer);
  const hw::DeviceTraits unknown = catalog.traits(hw::DeviceRole::Bus, "nothing");
  EXPECT_FALSE(unknown.keyboard || unknown.mouse || unknown.printer) << "不认识的类型没有任何特性";
}

TEST(HardwareCatalog, OnlyKeyboardsMayHaveAKeymap) {
  const StandardHardwareCatalog catalog;
  hw::HardwareDevice mouse = deviceSpec("mouse", "mouse-ps2");
  mouse.keymap["KeyA"] = "KeyB";
  EXPECT_NE(catalog.check(hw::DeviceRole::Port, mouse).find("不能写键位表"), std::string::npos);
  hw::HardwareDevice speech = busSpec("speech", "speech-lpc", {hw::RegisterRoute{0x4600, 0xFFFF, "status", "data"}});
  speech.keymap["KeyA"] = "KeyB";
  EXPECT_NE(catalog.check(hw::DeviceRole::Bus, speech).find("不能写键位表"), std::string::npos);
}

TEST(HardwareCatalog, TheStatusLinePrinterTakesTheInputPortItIsWiredTo) {
  const StandardHardwareCatalog catalog;
  hw::HardwareDevice printer = deviceSpec("printer", "printer-status-line");
  printer.options["port"] = std::int64_t{1};
  EXPECT_EQ(catalog.check(hw::DeviceRole::Port, printer), "");
  printer.options["port"] = std::int64_t{2};
  EXPECT_EQ(catalog.check(hw::DeviceRole::Port, printer), "");
  printer.options["port"] = std::int64_t{3};
  EXPECT_NE(catalog.check(hw::DeviceRole::Port, printer), "") << "只有 $4016、$4017 两个输入口";
}

/** 接着打印机的并口：状态线是在线、不忙。 */
class ConnectedPort final : public hw::ParallelPort {
 public:
  void writeData(std::uint8_t /*value*/) override {}
  void setStrobeN(bool /*high*/) override {}
  void setSelectPrinterN(bool /*high*/) override {}
  void setLineFeedN(bool /*high*/) override {}
  void setReset(bool /*high*/) override {}
  [[nodiscard]] bool ack() const override { return true; }
  [[nodiscard]] bool paperOut() const override { return false; }
  [[nodiscard]] bool select() const override { return true; }
  [[nodiscard]] bool error() const override { return false; }
  [[nodiscard]] bool busyN() const override { return true; }
  void reset() override {}
};

TEST(HardwareCatalog, TheStatusLinePrinterOccupiesItsPadSocketOnlyWhileAPrinterIsAttached) {
  const StandardHardwareCatalog catalog;
  MasterScheduler scheduler;
  hw::HardwareDevice spec = deviceSpec("printer", "printer-status-line");
  spec.options["port"] = std::int64_t{2};
  const hw::DeviceEnvironment without{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, nullptr, noPrinter};
  const auto idle = catalog.createPort(spec, without)->padSocket();
  ASSERT_TRUE(idle.has_value());
  EXPECT_FALSE(idle->connected) << "不接打印机时不占用手柄插座";
  ConnectedPort port;
  const hw::DeviceEnvironment with{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, nullptr, port};
  const auto busy = catalog.createPort(spec, with)->padSocket();
  ASSERT_TRUE(busy.has_value());
  EXPECT_TRUE(busy->connected);
  EXPECT_EQ(busy->pad, 1U) << "port 2 是手柄 2 的插座";
  EXPECT_EQ(busy->occupant, hw::PadOccupant::Printer);
}

TEST(HardwareCatalog, AMouseInThePadSocketIsConnectedFromItsFirstEventUntilItLeaves) {
  const StandardHardwareCatalog catalog;
  MasterScheduler scheduler;
  const hw::DeviceEnvironment environment{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, nullptr, noPrinter};
  for (const char* type : {"mouse-subor24", "mouse-ps2"}) {
    const std::unique_ptr<hw::PortDevice> mouse = catalog.createPort(deviceSpec("mouse", type), environment);
    EXPECT_FALSE(mouse->padSocket()->connected) << type << "：界面没有捕获鼠标时不占用插座";
    hw::MouseInput input{};
    input.kind = hw::MouseKind::Move;
    mouse->mouse(input);
    EXPECT_TRUE(mouse->padSocket()->connected) << type;
    EXPECT_EQ(mouse->padSocket()->occupant, hw::PadOccupant::Mouse);
    input.kind = hw::MouseKind::Leave;
    mouse->mouse(input);
    EXPECT_FALSE(mouse->padSocket()->connected) << type << "：放开鼠标后让出插座";
  }
}

TEST(HardwareCatalog, TheBungKeyboardReportsAKeyOnTheNextFrameAsAnIrqEvent) {
  const StandardHardwareCatalog catalog;
  MasterScheduler scheduler;
  const hw::DeviceEnvironment environment{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, nullptr, noPrinter};
  const std::unique_ptr<hw::CartridgeDevice> keyboard = catalog.createBus(deviceSpec("keyboard", "keyboard-bung"), environment);
  std::vector<std::string> events;
  keyboard->setEventListener([&](std::string_view event) { events.emplace_back(event); });
  keyboard->reset(true);
  EXPECT_TRUE(keyboard->setKey("KeyA", true));
  EXPECT_FALSE(keyboard->setKey("NoSuchKey", true));
  EXPECT_TRUE(events.empty()) << "按键在下一帧才报告";
  scheduler.advance(static_cast<hw::MasterTime>(FLOPPY_CLOCK_HZ / FRAMES_PER_SECOND));
  EXPECT_EQ(events, (std::vector<std::string>{"irq"}));
  keyboard->readRegister("status", false);
  EXPECT_EQ(keyboard->state("requesting"), 1U) << "peek 不清中断请求";
  keyboard->readRegister("status", true);
  EXPECT_EQ(events, (std::vector<std::string>{"irq", "irqRelease"}));
}

TEST(HardwareCatalog, TheBungMouseHandsOverItsMotionAsAThreeByteReport) {
  const StandardHardwareCatalog catalog;
  MasterScheduler scheduler;
  const hw::DeviceEnvironment environment{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, nullptr, noPrinter};
  const std::unique_ptr<hw::CartridgeDevice> mouse = catalog.createBus(deviceSpec("mouse", "mouse-bung"), environment);
  mouse->reset(true);
  hw::MouseInput input{};
  input.kind = hw::MouseKind::Move;
  input.dx = 3;
  input.dy = -2;
  input.buttons = 1;
  EXPECT_TRUE(mouse->mouse(input));
  EXPECT_EQ(mouse->readRegister("report0", true), 0xC0) << "没有取走之前是空报告";
  mouse->writeRegister("take", 0);
  EXPECT_EQ(mouse->readRegister("report0", true), 0xEC) << "左键与纵向位移的高两位";
  EXPECT_EQ(mouse->readRegister("report1", true), 0x83);
  EXPECT_EQ(mouse->readRegister("report2", true), 0xBE);
}

TEST(HardwareCatalog, CheckRejectsUnknownOptionsBadRegisterNamesAndBadKeymaps) {
  const StandardHardwareCatalog catalog;

  hw::HardwareDevice fdc = busSpec("fdc", "fdc-upd765", {hw::RegisterRoute{0x4304, 0xFFFF, "r4", "r5"}});
  EXPECT_EQ(catalog.check(hw::DeviceRole::Bus, fdc), "");
  fdc.options["speed"] = std::int64_t{1};
  EXPECT_NE(catalog.check(hw::DeviceRole::Bus, fdc).find("不认识的选项"), std::string::npos);
  fdc.options.clear();
  fdc.routes = {hw::RegisterRoute{0x4304, 0xFFFF, "r8", ""}};
  EXPECT_NE(catalog.check(hw::DeviceRole::Bus, fdc).find("读寄存器只能是 r0、r1"), std::string::npos);
  fdc.routes = {hw::RegisterRoute{0x4304, 0xFFFF, "", "data"}};
  EXPECT_NE(catalog.check(hw::DeviceRole::Bus, fdc).find("写寄存器只能是 r0、r1"), std::string::npos);

  hw::HardwareDevice speech = busSpec("speech", "speech-lpc", {hw::RegisterRoute{0x4600, 0xFFFF, "status", "data"}});
  EXPECT_EQ(catalog.check(hw::DeviceRole::Bus, speech), "");
  speech.routes = {hw::RegisterRoute{0x4600, 0xFFFF, "status", "yuxing"}};
  EXPECT_NE(catalog.check(hw::DeviceRole::Bus, speech).find("写寄存器只能是"), std::string::npos) << "裕兴式写入的寄存器叫 scrambled";
  speech.routes = {hw::RegisterRoute{0x4600, 0xFFFF, "status", "scrambled"}};
  EXPECT_EQ(catalog.check(hw::DeviceRole::Bus, speech), "");
  speech.options["variant"] = std::int64_t{1};
  EXPECT_NE(catalog.check(hw::DeviceRole::Bus, speech).find("必须是文字"), std::string::npos);
  speech.options.clear();
  speech.routes = {hw::RegisterRoute{0x4600, 0xFFFF, "status", "data"}};
  speech.options["variant"] = std::string("mars");
  EXPECT_NE(catalog.check(hw::DeviceRole::Bus, speech).find("variant"), std::string::npos);

  hw::HardwareDevice keyboard = deviceSpec("keyboard", "keyboard-subor");
  EXPECT_EQ(catalog.check(hw::DeviceRole::Port, keyboard), "");
  keyboard.keymap["KeyZ"] = "NoSuchKey";
  EXPECT_NE(catalog.check(hw::DeviceRole::Port, keyboard).find("不在这个键盘上"), std::string::npos);
}

TEST(HardwareCatalog, TheFloppyControllerNeedsTheFloppyOfTheHost) {
  const StandardHardwareCatalog catalog;
  MasterScheduler scheduler;
  const hw::DeviceEnvironment environment{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, nullptr, noPrinter};
  try {
    static_cast<void>(catalog.createBus(deviceSpec("fdc", "fdc-upd765"), environment));
    FAIL() << "主机没有软驱时应当抛出异常";
  } catch (const ember::shared::CoreError& error) {
    EXPECT_EQ(error.code(), hw::ERROR_FLOPPY_UNAVAILABLE);
  }
}

TEST(HardwareCatalog, TheFloppyControllerReadsAndWritesRegistersByName) {
  const StandardHardwareCatalog catalog;
  MasterScheduler scheduler;
  Floppy floppy;
  const hw::DeviceEnvironment environment{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, &floppy.bay, noPrinter};
  const std::unique_ptr<hw::CartridgeDevice> fdc = catalog.createBus(deviceSpec("fdc", "fdc-upd765"), environment);
  fdc->reset(true);
  EXPECT_EQ(fdc->readRegister("r4", true), 0x80) << "复位后主状态是“就绪、等命令字节”";
  EXPECT_EQ(fdc->readRegister("r4", false), 0x80);
  EXPECT_NO_THROW(fdc->writeRegister("r2", 0x1C));
  EXPECT_THROW(static_cast<void>(fdc->readRegister("r8", true)), std::out_of_range);
  EXPECT_THROW(static_cast<void>(fdc->readRegister("status", true)), std::out_of_range);
  EXPECT_THROW(fdc->writeRegister("data", 0), std::out_of_range);
  EXPECT_THROW(static_cast<void>(fdc->state("nothing")), std::out_of_range);
}

TEST(HardwareCatalog, TheFloppyControllerReportsTheDriveAndNotifiesInterruptsAsEvents) {
  const StandardHardwareCatalog catalog;
  MasterScheduler scheduler;
  Floppy floppy;
  const hw::DeviceEnvironment environment{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, &floppy.bay, noPrinter};
  const std::unique_ptr<hw::CartridgeDevice> fdc = catalog.createBus(deviceSpec("fdc", "fdc-upd765"), environment);
  std::vector<std::string> events;
  fdc->setEventListener([&events](std::string_view name) { events.emplace_back(name); });
  fdc->reset(true);

  EXPECT_EQ(fdc->state("inserted"), 0U);
  floppy.drive->insertImage(std::vector<std::uint8_t>(1440 * 1024), false, "a.img");
  EXPECT_EQ(fdc->state("inserted"), 1U) << "盘片留在驱动器里，随时可以插拔";
  EXPECT_EQ(fdc->state("cylinder"), 0U);

  // 离开复位后控制器轮询驱动器，约 1000 步之后请求中断。
  fdc->writeRegister("r2", 0x1C);
  EXPECT_EQ(fdc->state("motor"), 1U);
  scheduler.advance(1000 * FLOPPY_STEP);
  EXPECT_EQ(fdc->state("irq"), 1U);
  EXPECT_EQ(events, std::vector<std::string>{"irq"});

  fdc->setEventListener({});
  fdc->writeRegister("r2", 0x00);
  fdc->writeRegister("r2", 0x1C);
  scheduler.advance(1000 * FLOPPY_STEP);
  EXPECT_EQ(events.size(), 1U) << "取消通知之后不再回调";
}

TEST(HardwareCatalog, AKeyboardTakesItsKeymapIntoAccount) {
  const StandardHardwareCatalog catalog;
  MasterScheduler scheduler;
  const hw::DeviceEnvironment environment{scheduler, FLOPPY_CLOCK_HZ, FRAMES_PER_SECOND, hw::ClockDomain{12}, nullptr, noPrinter};

  hw::HardwareDevice spec = deviceSpec("keyboard", "keyboard-subor");
  spec.keymap["Home"] = "KeyA";
  const std::unique_ptr<hw::PortDevice> keyboard = catalog.createPort(spec, environment);
  EXPECT_TRUE(keyboard->setKey("KeyA", true));
  EXPECT_TRUE(keyboard->setKey("Home", true)) << "键位表把 Home 对应到键盘上的 KeyA";
  EXPECT_FALSE(keyboard->setKey("F24", true)) << "键盘上没有的键位被丢弃";
  EXPECT_EQ(keyboard->read(0x4016).drivenMask, 0) << "键盘只驱动 $4017 的位 1-4";
  EXPECT_EQ(keyboard->read(0x4017).drivenMask, 0x1E);
  EXPECT_THROW(static_cast<void>(keyboard->readRegister("scan", true)), std::out_of_range);
  EXPECT_THROW(keyboard->writeRegister("data", 0), std::out_of_range);
}

TEST(FcMachineHardware, ADendyDeclarationChangesTheFrameRate) {
  FcMachine ntsc;
  EXPECT_NEAR(ntsc.framesPerSecond(), 60.0988, 0.001);

  FcMachine dendy;
  hw::CartridgeHardware hardware;
  hardware.region = hw::Region::Dendy;
  dendy.applyCartridgeHardware(hardware);
  EXPECT_NEAR(dendy.framesPerSecond(), 50.006, 0.01);

  FcMachine longFrame;
  hardware.frameLines = 313;
  longFrame.applyCartridgeHardware(hardware);
  EXPECT_NEAR(longFrame.framesPerSecond(), 49.847, 0.01) << "每帧 313 行";
}

TEST(FcMachineHardware, DeclaredDevicesAreFoundByIdAndAKeyboardBelongsToTheMachine) {
  Floppy floppy;
  FcMachine machine(nullptr, std::make_shared<const StandardHardwareCatalog>(), floppy.drive, nullptr);
  EXPECT_FALSE(machine.keyboardIsMachineInput());
  EXPECT_FALSE(machine.hasMouse());

  hw::CartridgeHardware hardware;
  hardware.ports.push_back(deviceSpec("keyboard", "keyboard-subor"));
  hardware.bus.push_back(busSpec("fdc", "fdc-upd765", {hw::RegisterRoute{0x4304, 0xFFFF, "r4", ""}}));
  machine.applyCartridgeHardware(hardware);
  EXPECT_NE(machine.cartridgeDevice("keyboard"), nullptr);
  EXPECT_NE(machine.cartridgeDevice("fdc"), nullptr);
  EXPECT_EQ(machine.cartridgeDevice("nothing"), nullptr);
  EXPECT_TRUE(machine.keyboardIsMachineInput());
  EXPECT_FALSE(machine.hasMouse());
}

TEST(FcMachineHardware, AFloppyControllerNeedsAMachineWithAFloppy) {
  FcMachine machine(nullptr, std::make_shared<const StandardHardwareCatalog>());
  hw::CartridgeHardware hardware;
  hardware.bus.push_back(busSpec("fdc", "fdc-upd765", {hw::RegisterRoute{0x4304, 0xFFFF, "r4", ""}}));
  try {
    machine.applyCartridgeHardware(hardware);
    FAIL() << "没有软驱的主机不能创建软驱控制器";
  } catch (const ember::shared::CoreError& error) {
    EXPECT_EQ(error.code(), hw::ERROR_FLOPPY_UNAVAILABLE);
  }
}

TEST(FcMachineHardware, ADeviceTypeThatIsNotInTheCatalogIsRejected) {
  FcMachine machine(nullptr, std::make_shared<const StandardHardwareCatalog>());
  hw::CartridgeHardware hardware;
  hardware.bus.push_back(busSpec("radio", "radio", {hw::RegisterRoute{0x4304, 0xFFFF, "r4", ""}}));
  try {
    machine.applyCartridgeHardware(hardware);
    FAIL() << "不在目录里的设备类型应当被拒绝";
  } catch (const ember::shared::CoreError& error) {
    EXPECT_EQ(error.code(), hw::ERROR_DEVICE_UNKNOWN);
  }
}

}  // namespace
