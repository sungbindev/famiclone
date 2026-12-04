/*
 * ------------------------------------------------------------------------
 * 名称：device-support.hpp
 * 说明：设备目录里各设备共用的小部件：选项读取与检查、键位表、寄存器名错误。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <variant>

#include "contracts/hardware/cartridge-hardware.hpp"

namespace ember::bootstrap::devices {

/** 输入口上写 $4016 与读 $4017 的地址。 */
inline constexpr std::uint16_t PORT_WRITE_ADDRESS = 0x4016;
inline constexpr std::uint16_t PORT_READ_ADDRESS = 0x4017;

/**
 * 读设备选项里的文字。
 *
 * @param spec 设备声明。
 * @param key 选项名。
 * @param fallback 没有写这个选项时的取值。
 * @return 选项的文字；选项不是文字时返回空字符串。
 */
std::string textOption(const contracts::hardware::HardwareDevice& spec, const char* key,
                       const char* fallback);

/**
 * 检查设备声明里的选项名都在 allowed 里。
 *
 * @param spec 设备声明。
 * @param allowed 设备认识的选项名。
 * @return 合格返回空字符串，否则返回第一个不认识的选项的说明。
 */
std::string checkOptionNames(const contracts::hardware::HardwareDevice& spec,
                             std::initializer_list<std::string_view> allowed);

/**
 * 读设备选项里的布尔值。
 *
 * @param spec 设备声明。
 * @param key 选项名。
 * @param fallback 没有写这个选项时的取值。
 * @return 选项的值；选项不是布尔值时返回 fallback。
 */
bool boolOption(const contracts::hardware::HardwareDevice& spec, const char* key, bool fallback);

/**
 * 读设备选项里的整数。
 *
 * @param spec 设备声明。
 * @param key 选项名。
 * @param fallback 没有写这个选项时的取值。
 * @return 选项的值；选项不是整数时返回 fallback。
 */
std::int64_t intOption(const contracts::hardware::HardwareDevice& spec, const char* key,
                       std::int64_t fallback);

/**
 * 检查选项 key（如果写了）的类型：T 为 bool、std::int64_t 或 std::string。
 *
 * @return 合格返回空字符串，类型不对返回说明。
 */
template <typename T>
std::string checkOptionType(const contracts::hardware::HardwareDevice& spec, const char* key,
                            const char* typeName) {
  const auto found = spec.options.find(key);
  if (found == spec.options.end() || std::holds_alternative<T>(found->second)) return {};
  return std::string("选项 ") + key + " 必须是" + typeName;
}

/** 键位表：宿主上的物理键位名对应到设备自己的键位名，没写的键位照原名。 */
class KeyMap {
 public:
  explicit KeyMap(const std::map<std::string, std::string>& entries) : entries_(entries) {}

  /** 把物理键位名换成设备的键位名。 */
  [[nodiscard]] std::string_view resolve(std::string_view code) const;

 private:
  std::map<std::string, std::string> entries_;
};

/**
 * 设备没有 name 这个寄存器或状态时抛出的错误。
 *
 * @param device 设备类型名。
 * @param name 寄存器或状态名。
 * @throws std::out_of_range 总是抛出。
 */
[[noreturn]] void unknownRegister(std::string_view device, std::string_view name);

}  // namespace ember::bootstrap::devices
