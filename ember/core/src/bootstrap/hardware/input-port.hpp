/*
 * ------------------------------------------------------------------------
 * 名称：input-port.hpp
 * 说明：$4016-$4017 输入口：下层是手柄口与 APU 的帧计数器，上层按顺序接一组信号源（键盘、鼠标、
 *       磁带、打印机状态线等）；各机型与卡带声明的设备共用这一份。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：合并规则：
 *       1. 手柄口只接到接线表里的位（padMask），其余位由接线表定成固定值（fixedMask、fixedValue）
 *          或不驱动（开放总线）；
 *       2. 接在单独信号线上的信号源与下层按线或合并：读数的每一位是各方驱动值的或；
 *       3. 插在手柄插座上的信号源（鼠标、接在手柄数据线上的打印机状态线）驱动的位取代下层的值；
 *       4. 每次读写都交给下层与全部信号源，读数按接上的顺序合并。
 *       写入原样交给下层（手柄的锁存线、APU 的帧计数器）与全部信号源。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "contracts/hardware/bus-device.hpp"
#include "contracts/hardware/input-port-device.hpp"

namespace ember::bootstrap::hardware {

/** 输入口的两个地址：$4016（手柄口 1，写它是手柄的锁存线）与 $4017（手柄口 2，写它是 APU 的帧计数器）。 */
inline constexpr std::uint16_t PORT_4016_ADDRESS = 0x4016;
inline constexpr std::uint16_t PORT_4017_ADDRESS = 0x4017;

/** 输入口的 $4016、$4017 各自的接线：哪些位来自手柄口，哪些位是固定值。 */
struct InputPortWiring {
  /** 来自手柄口的位。 */
  std::uint8_t padMask;
  /** 总是驱动的位（不接任何信号源时的值见 fixedValue）。 */
  std::uint8_t fixedMask;
  /** fixedMask 里各位不接信号源时的值。 */
  std::uint8_t fixedValue;
};

/** 信号源与下层的合并方式。 */
enum class InputMerge : std::uint8_t {
  /** 接在单独的信号线上，按线或合并。 */
  Or,
  /** 插在手柄插座上，驱动的位取代下层的值。 */
  Replace,
};

/** 接在输入口上的一个信号源与它的合并方式。 */
struct InputPortLayer {
  /** 信号源，生存期由持有者负责，要长于它接在输入口上的时间。 */
  contracts::hardware::InputPortDevice* device;
  /** 合并方式。 */
  InputMerge merge;
};

/** $4016、$4017 的标准接线：手柄口驱动低 5 位，其余位是开放总线。 */
inline constexpr std::array<InputPortWiring, 2> STANDARD_INPUT_WIRING{{{0x1F, 0x00, 0x00}, {0x1F, 0x00, 0x00}}};

/** $4016-$4017 输入口。 */
class InputPort final : public contracts::hardware::BusDevice {
 public:
  /**
   * @param padApu 手柄口与 APU 帧计数器的转接设备，读写都先交给它。
   * @param wiring $4016、$4017 各自的接线。
   */
  explicit InputPort(contracts::hardware::BusDevice& padApu,
                     std::array<InputPortWiring, 2> wiring = STANDARD_INPUT_WIRING);

  /** 换掉接在上面的全部信号源，读数按 layers 的顺序合并。 */
  void setLayers(std::vector<InputPortLayer> layers) { layers_ = std::move(layers); }

  /** 读 $4016 或 $4017：按文件头的规则合并下层与各信号源的读数。 */
  contracts::hardware::BusRead read(std::uint16_t address) override;

  /** 写 $4016 或 $4017：交给下层与全部信号源。 */
  void write(std::uint16_t address, std::uint8_t value) override;

 private:
  /** 手柄口与 APU 帧计数器的转接设备。 */
  contracts::hardware::BusDevice& padApu_;
  /** $4016、$4017 各自的接线。 */
  std::array<InputPortWiring, 2> wiring_;
  /** 接在上面的信号源，按合并顺序。 */
  std::vector<InputPortLayer> layers_;
};

}  /* namespace ember::bootstrap::hardware */
