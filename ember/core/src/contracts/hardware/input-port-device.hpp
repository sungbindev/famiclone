/*
 * ------------------------------------------------------------------------
 * 名称：input-port-device.hpp
 * 说明：硬件契约：接在输入口 $4016-$4017 上的信号源（键盘、鼠标、磁带、打印机状态线等）的接口。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：输入口把每次读写交给接在上面的全部信号源，读数按 bootstrap/hardware/input-port.hpp 的规则合并；
 *       信号源只回答它驱动的位，其余位交给手柄口与其他信号源。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstdint>

#include "contracts/hardware/bus-device.hpp"

namespace ember::contracts::hardware {

/** 接在输入口 $4016-$4017 上的信号源。 */
class InputPortDevice {
 public:
  virtual ~InputPortDevice() = default;

  /**
   * 程序写 $4016 或 $4017。
   *
   * @param address $4016 或 $4017。
   * @param value 写入的值。
   */
  virtual void write(std::uint16_t address, std::uint8_t value) = 0;

  /**
   * 程序读 $4016 或 $4017。
   *
   * @param address $4016 或 $4017。
   * @return 信号源驱动的位（drivenMask）与它们的值；不驱动任何位时返回 releaseBus()。
   */
  [[nodiscard]] virtual BusRead read(std::uint16_t address) = 0;
};

}  /* namespace ember::contracts::hardware */
