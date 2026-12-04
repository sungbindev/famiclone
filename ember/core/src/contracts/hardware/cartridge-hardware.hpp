/*
 * ------------------------------------------------------------------------
 * 名称：cartridge-hardware.hpp
 * 说明：硬件契约：插件清单声明的学习机硬件：制式、接在输入口 $4016-$4017 上的设备、接在卡带地址范围内的设备，以及设备的统一接口与设备目录。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：设备由主机按声明从目录里创建并持有，卡带的寄存器路由与脚本的 ctx.device 只引用它们；
 *       设备的实现在 logic/hardware，只在组装根（bootstrap/machines/common）登记到目录里，插件只能按类型名选择设备，不能改设备内部。
 *       设备的寄存器与状态按名字访问，名字由设备类型规定；名字不认识时抛出 std::out_of_range。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "contracts/hardware/bus-device.hpp"
#include "contracts/hardware/floppy-drive.hpp"
#include "contracts/hardware/input-event.hpp"
#include "contracts/hardware/parallel-port.hpp"
#include "contracts/hardware/scheduler.hpp"

namespace ember::contracts::hardware {

/** 设备类型不在目录里。 */
inline constexpr std::string_view ERROR_DEVICE_UNKNOWN = "hardware.deviceUnknown";

/** 设备需要软驱，主机没有提供。 */
inline constexpr std::string_view ERROR_FLOPPY_UNAVAILABLE = "hardware.floppyUnavailable";

/** 制式：Ntsc 是经典 FC 的 NTSC，Dendy 是每帧 312 行（可以加到 313 行）、CPU 约 1.7734 MHz 的 50 Hz 制式。 */
enum class Region : std::uint8_t { Ntsc, Dendy };

/** 设备的选项值。 */
using OptionValue = std::variant<bool, std::int64_t, std::string>;

/** 卡带地址到设备寄存器的路由：地址按掩码相与后等于 address 时，读、写分别交给名字为 read、write 的寄存器，名字为空表示这个方向不处理。 */
struct RegisterRoute {
  std::uint16_t address{0};
  std::uint16_t mask{0xFFFF};
  std::string read;
  std::string write;
};

/** 清单声明的一个设备。 */
struct HardwareDevice {
  /** 清单里的标识，脚本用它经 ctx.device 访问设备。 */
  std::string id;
  /** 目录里的类型名。 */
  std::string type;
  std::map<std::string, OptionValue> options;
  /** 键位表：宿主上的物理键位名对应到设备自己的键位名，只写与设备默认键位不同的项。 */
  std::map<std::string, std::string> keymap;
  /** 卡带地址范围内的设备占的地址范围，两端都包含；输入口设备与没有路由的设备不用。 */
  std::uint16_t first{0};
  std::uint16_t last{0};
  /** 卡带地址范围内的设备的寄存器路由；没有路由的设备不占地址，只经脚本的 ctx.device 访问；输入口设备不用。 */
  std::vector<RegisterRoute> routes;
};

/** 一张卡带（学习机）声明的全部硬件。 */
struct CartridgeHardware {
  Region region{Region::Ntsc};
  /** 每帧的行数，0 表示用制式的默认值；只对 Dendy 有意义。 */
  std::uint16_t frameLines{0};
  /** 接在输入口 $4016-$4017 上的设备。 */
  std::vector<HardwareDevice> ports;
  /** 接在卡带地址范围内的设备。 */
  std::vector<HardwareDevice> bus;

  [[nodiscard]] bool empty() const noexcept { return region == Region::Ntsc && frameLines == 0 && ports.empty() && bus.empty(); }
};

/** 清单声明的设备的共同接口，脚本经 ctx.device(id) 访问。 */
class CartridgeDevice {
 public:
  virtual ~CartridgeDevice() = default;

  /** 复位；power 为 true 是上电，false 是软复位。 */
  virtual void reset(bool power) = 0;

  /**
   * 按寄存器名读。
   * @param sideEffects 为 false 时不改变设备状态（调试读与脚本的 peek）。
   * @throws std::out_of_range 设备没有这个寄存器。
   */
  virtual std::uint8_t readRegister(std::string_view name, bool sideEffects) = 0;

  /** 按寄存器名写。 @throws std::out_of_range 设备没有这个寄存器。 */
  virtual void writeRegister(std::string_view name, std::uint8_t value) = 0;

  /** 设备公开的状态（只读，如软驱的盘片是否插入）。 @throws std::out_of_range 设备没有这项状态。 */
  [[nodiscard]] virtual std::uint32_t state(std::string_view name) const = 0;

  /** 设备产生的声音（单声道，范围 -1 到 1）混进 samples；没有声音的设备不用重写。 */
  virtual void mixAudio(std::vector<float>& samples) { static_cast<void>(samples); }

  /**
   * 设置事件通知：设备发生事件（如软驱控制器请求中断）时调用 listener(事件名)，空函数表示取消；不产生事件的设备不用重写。
   * 事件名由设备类型规定；通知只在模拟线程上发生，listener 不能保存到设备销毁之后。
   */
  virtual void setEventListener(std::function<void(std::string_view)> listener) { static_cast<void>(listener); }

  /** 按下或松开一个键；设备上有这个键位返回 true，没有键盘的设备不用重写。 */
  virtual bool setKey(std::string_view code, bool down) {
    static_cast<void>(code);
    static_cast<void>(down);
    return false;
  }

  /** 鼠标事件；设备是鼠标返回 true，不是鼠标的设备不用重写。 */
  virtual bool mouse(const MouseInput& input) {
    static_cast<void>(input);
    return false;
  }

  /** 松开全部按键。 */
  virtual void releaseAll() {}
};

/** 接在输入口 $4016-$4017 上的设备：键盘、鼠标。 */
class PortDevice : public CartridgeDevice {
 public:
  /** 写 $4016 或 $4017。 */
  virtual void write(std::uint16_t address, std::uint8_t value) = 0;

  /** 读 $4016 或 $4017：返回设备驱动的位与掩码，其余位由手柄口决定。 */
  [[nodiscard]] virtual BusRead read(std::uint16_t address) = 0;
};

/** 主机提供的软驱：驱动器是独立于主机的设备，盘片随时可以插拔；设备创建时接入，销毁时解除。 */
class FloppyBay {
 public:
  virtual ~FloppyBay() = default;

  /** 驱动器。 */
  virtual FloppyDrive& drive() = 0;

  /** owner 接入驱动器；之后马达的开关经主机的软驱活动通知界面。 */
  virtual void attach(const void* owner) = 0;

  /** 解除 owner 的接入；新的接入者已经接入时不受影响。 */
  virtual void detach(const void* owner) = 0;
};

/** 设备创建时能用到的主机资源。 */
struct DeviceEnvironment {
  /** 主机的调度器，设备按它推进时间。 */
  Scheduler* scheduler{nullptr};
  /** 主时钟频率（赫兹）。 */
  double masterClockHz{0};
  /** CPU 的时钟域。 */
  ClockDomain cpuClock{1};
  /** 主机的软驱；主机没有软驱时为空。 */
  FloppyBay* floppy{nullptr};
  /** 主机的并口：接着主机打印机或没有接打印机的空口（NullParallelPort），不为空；设备把数据与控制线送给它，从它读状态线。 */
  ParallelPort* printer{nullptr};
};

/** 设备的角色：输入口设备或卡带地址范围内的设备。 */
enum class DeviceRole : std::uint8_t { Port, Bus };

/** 设备目录：按类型名创建主机里已有的设备，供插件清单的 hardware 引用。 */
class HardwareCatalog {
 public:
  virtual ~HardwareCatalog() = default;

  /** 是否有这种角色、这个类型名的设备。 */
  [[nodiscard]] virtual bool knows(DeviceRole role, std::string_view type) const = 0;

  /** 检查清单里的一个设备声明（选项、键位、寄存器名）；合格返回空字符串，否则返回说明。 */
  [[nodiscard]] virtual std::string check(DeviceRole role, const HardwareDevice& spec) const = 0;

  /** 创建输入口设备，类型必须是 knows 为真的 Port 类型。 */
  [[nodiscard]] virtual std::unique_ptr<PortDevice> createPort(const HardwareDevice& spec, const DeviceEnvironment& environment) const = 0;

  /** 创建卡带地址范围内的设备，类型必须是 knows 为真的 Bus 类型。 */
  [[nodiscard]] virtual std::unique_ptr<CartridgeDevice> createBus(const HardwareDevice& spec, const DeviceEnvironment& environment) const = 0;
};

}  // namespace ember::contracts::hardware
