/*
 * ------------------------------------------------------------------------
 * 名称：shell-state.hpp
 * 说明：界面状态的类型、默认值与校验：窗口是否始终置顶、画面色彩、画面尺寸、
 *       媒体库是否开着、上次选择的机型、手动关掉“自动收缩”的底部面板、
 *       用户修改过的快捷键、选的打印机与纸、上次显示更新记录时的应用版本、媒体库的目录。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：规则与文件格式（config/shell-state.json）见 docs/05-界面.md 第 9 节；
 *       读到的内容逐项校验，不合格的项用默认值，不影响其他项；窗口位置、窗口大小与是否最大化都不保存，底部面板是否展开与当前页签也不保存。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "shared/screen/screen-layout.hpp"

namespace ember::win32::shared {

/** 画面尺寸倍数的取值范围。 */
inline constexpr int kMinScreenSize = 1;
inline constexpr int kMaxScreenSize = 5;

/** 打印机的三种选择（与核心 media.printerSetModel 的 model 一致）。 */
inline constexpr const char* kNoPrinter = "none";
inline constexpr const char* kNinePinPrinter = "pins9";
inline constexpr const char* kTwentyFourPinPrinter = "pins24";

/** 打印纸的两种选择（与核心 media.printerSetPaper 的 paper 一致）。 */
inline constexpr const char* kNarrowPaper = "narrow";
inline constexpr const char* kWidePaper = "wide";

/** 外壳需要保存的选择。 */
struct ShellLayout {
  /** “机器→选择机型”里上次选的机型标识；为空表示没选过。 */
  std::optional<std::string> selectedMachine;
  /** 用户手动关掉“自动收缩”的底部面板标识，没有重复。 */
  std::vector<std::string> autoCollapseOffPanels;
  /** 窗口是否始终置顶，下次启动沿用；没保存过为 false。 */
  bool alwaysOnTop{false};
  /** 画面色彩（设置→画面色彩），下次启动沿用；没保存过为彩色。 */
  ScreenColor screenColor{kDefaultScreenColor};
  /** 画面尺寸（设置→画面尺寸）当前选的倍数，1 到 5，只用来给菜单打对勾；每次启动重置为 3（启动窗口固定是 3 倍）。 */
  std::optional<int> screenSize;
  /** “媒体库”对话框是否开着，下次启动沿用（开着就同时打开）；没保存过为 false。 */
  bool fileManagerOpen{false};
  /** 用户修改过的快捷键：命令标识到快捷键文字，空串表示清除；没有修改的命令不在里面。 */
  std::map<std::string, std::string> keybindings;
  /**
   * 系统栏打印机面板里选的打印机：none 不接、pins9 9 针、pins24 24 针，所有机型共用，
   * 启动时送给核心；没保存过为不接。
   */
  std::string printerModel{kNoPrinter};
  /**
   * 打印机面板里选的纸：narrow 窄行、
   * wide 宽行（只有 24 针打印机认），启动时送给核心；没保存过为窄行。
   */
  std::string printerPaper{kNarrowPaper};

  friend bool operator==(const ShellLayout&, const ShellLayout&) = default;
};

/** 需要保存的全部界面状态。 */
struct ShellState {
  ShellLayout layout;
  /** 上次显示更新记录时的应用版本；为空表示没有记录。 */
  std::optional<std::string> releaseNotesVersion;
  /** “媒体库”的目录（用户在系统窗口里选的文件夹的完整路径）；为空表示没有设置。 */
  std::optional<std::string> fileManagerRoot;
};

/**
 * 解析保存的界面状态；内容缺失或损坏时得到默认值，单项不合格时只替换那一项。
 * @param raw 读到的内容。
 */
[[nodiscard]] ShellState parseShellState(const nlohmann::json& raw);

/** 转成要保存的内容。 */
[[nodiscard]] nlohmann::json toJson(const ShellState& state);

}  // namespace ember::win32::shared
