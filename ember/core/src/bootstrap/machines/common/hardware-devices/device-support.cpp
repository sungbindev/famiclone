/*
 * ------------------------------------------------------------------------
 * 名称：device-support.cpp
 * 说明：设备目录里各设备共用的小部件的实现，见 device-support.hpp。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：无
 * ------------------------------------------------------------------------
 */

#include "bootstrap/machines/common/hardware-devices/device-support.hpp"

#include <stdexcept>
#include <variant>

namespace ember::bootstrap::devices {

namespace hw = contracts::hardware;

/** 读选项里的文字：没有这个选项取 fallback，选项不是文字时取空字符串。 */
std::string textOption(const hw::HardwareDevice& spec, const char* key, const char* fallback) {
  const auto found = spec.options.find(key);
  if (found == spec.options.end()) return fallback;
  const auto* text = std::get_if<std::string>(&found->second);
  return text != nullptr ? *text : std::string();
}

/** 逐项核对选项名，遇到不在 allowed 里的第一项就返回说明。 */
std::string checkOptionNames(const hw::HardwareDevice& spec,
                             std::initializer_list<std::string_view> allowed) {
  for (const auto& [name, value] : spec.options) {
    bool known = false;
    for (const std::string_view item : allowed) known = known || item == name;
    if (!known) return "不认识的选项：" + name;
  }
  return {};
}

/** 选项是布尔值就取它，没有写或类型不对取 fallback。 */
bool boolOption(const hw::HardwareDevice& spec, const char* key, bool fallback) {
  const auto found = spec.options.find(key);
  if (found == spec.options.end()) return fallback;
  const auto* value = std::get_if<bool>(&found->second);
  return value != nullptr ? *value : fallback;
}

/** 选项是整数就取它，没有写或类型不对取 fallback。 */
std::int64_t intOption(const hw::HardwareDevice& spec, const char* key, std::int64_t fallback) {
  const auto found = spec.options.find(key);
  if (found == spec.options.end()) return fallback;
  const auto* value = std::get_if<std::int64_t>(&found->second);
  return value != nullptr ? *value : fallback;
}

/** 表里有就换成设备的键位名，没有就照原名。 */
std::string_view KeyMap::resolve(std::string_view code) const {
  const auto found = entries_.find(std::string(code));
  return found == entries_.end() ? code : std::string_view(found->second);
}

/** 抛出带设备名与寄存器名的越界错误，设备目录之外的调用方按 out_of_range 处理。 */
void unknownRegister(std::string_view device, std::string_view name) {
  throw std::out_of_range(std::string(device) + " 没有这个寄存器：" + std::string(name));
}

}  // namespace ember::bootstrap::devices
