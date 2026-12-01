/*
 * ------------------------------------------------------------------------
 * 名称：screen-widget.hpp
 * 说明：显示区里的运行画面：在显示区里居中放一个按显示比例缩放的画面框（不变形，剩余的地方是页面底色），画面框里是 Direct3D 画面子窗口；可聚焦，持有焦点（且窗口在前台）时采集键盘（学习机与接入 Family BASIC 键盘时独占，经典 FC 不独占）；采集鼠标并交给输入端口；按状态叠上提示位图。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：规则见 docs/05-界面.md 第 2、7 节：
 *       画面框的显示宽高比固定为标准帧（256x240）在当前画面比例下的显示宽高比（默认 128:105；关闭“显示全部 240 行”时按 256x224 计算），尽量放大；全屏且首选项“全屏时的画面”为“拉伸铺满”时，画面框铺满整个显示区、不保持比例；
 *       机器带鼠标且首选项“进入画面使用机器鼠标”打开：指针在画面框里时隐藏 Windows 光标，指针的移动量、按键与滚轮交给机器的鼠标；指针移出画面框或窗口不在前台时显示 Windows 光标，机器不再收到鼠标事件；
 *       键盘独占时画面右下角显示“键盘已被机器独占，快捷键无效”提示框，4 秒后消失，机器断电、重新开机或复位后再次显示；
 *       不画键盘焦点框（画面区持有焦点才能把按键转给机器）。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstdint>
#include <functional>
#include <optional>

#include "contracts/input/screen-input.hpp"
#include "contracts/runtime/runtime-model.hpp"
#include "contracts/runtime/screen-host.hpp"
#include "rujian/ui/widget.hpp"
#include "ui/runtime/screen-overlay-view.hpp"

namespace ember::win32::ui {

/** 运行画面。 */
class ScreenWidget final : public rujian::ui::Widget {
 public:
  /** 三者都必须比本控件活得久。 */
  ScreenWidget(contracts::RuntimeModel& model, contracts::ScreenHost& host, contracts::ScreenInput& input);
  ~ScreenWidget() override;

  /** 窗口是否在前台：不在前台时关闭键盘采集，机器鼠标让出。 */
  void setWindowActive(bool active);
  /** 窗口是否全屏：全屏且首选项选了“拉伸铺满”时，画面框铺满整个显示区。 */
  void setFullScreen(bool fullScreen);
  /** 把键盘焦点交给画面区（操作结束后键盘才能继续控制游戏）。 */
  void focusScreen();
  /** 画面子窗口此刻的矩形（设备像素，测试用）。 */
  [[nodiscard]] const shared::ScreenRect& deviceRect() const { return deviceRect_; }
  /** 键盘独占的提示此刻是否显示，以及指针是否在画面框里使用着机器鼠标（测试用）。 */
  [[nodiscard]] bool keyboardHintShown() const { return keyboardHintShown_; }
  [[nodiscard]] bool usingMachineMouse() const { return overBox_; }

  [[nodiscard]] rujian::ui::Size measure(rujian::ui::Size available) override { return available; }
  void arrange(const rujian::ui::Rect& bounds) override;
  void paint(rujian::ui::Canvas& canvas) override;
  [[nodiscard]] bool focusable() const override { return true; }
  [[nodiscard]] rujian::ui::CursorKind cursor() const override { return overBox_ ? rujian::ui::CursorKind::None : rujian::ui::CursorKind::Arrow; }
  bool onMouseDown(const rujian::ui::MouseEvent& event) override;
  bool onMouseUp(const rujian::ui::MouseEvent& event) override;
  bool onMouseMove(const rujian::ui::MouseEvent& event) override;
  bool onMouseWheel(const rujian::ui::MouseEvent& event) override;
  void onStateChanged() override;
  void onTimer(unsigned id) override;

 private:
  void refresh();
  void applyView();
  [[nodiscard]] bool stretching() const;
  void updateBox();
  void updateKeyboard();
  void updateOverlay();
  /** 指针在机器鼠标的位置上跟随：在画面框里就把移动量交给机器，移出画面框就让出；返回指针是否在画面框里。 */
  bool followMachineMouse(const rujian::ui::MouseEvent& event);
  /** 机器鼠标立即让出：正在使用时松开机器鼠标的所有按键。 */
  void dropMachineMouse();
  void updateHints();
  /** 窗口坐标（逻辑像素）换算成画面子窗口里的设备像素。 */
  [[nodiscard]] rujian::ui::Point toDevice(rujian::ui::Point position) const;
  [[nodiscard]] static int buttonBit(rujian::ui::MouseButton button);

  contracts::RuntimeModel& model_;
  contracts::ScreenHost& host_;
  contracts::ScreenInput& input_;
  std::function<void()> unsubscribe_;
  contracts::RuntimeView view_;
  /** 画面框（逻辑像素，窗口坐标）与对应的设备像素矩形。 */
  rujian::ui::Rect box_;
  shared::ScreenRect deviceRect_;
  bool windowActive_{true};
  bool fullScreen_{false};
  contracts::KeyboardMode keyboardMode_{contracts::KeyboardMode::Off};
  /** 键盘独占的提示：是否显示、上一次是否满足显示条件，以及计时器。 */
  bool keyboardHintShown_{false};
  bool keyboardHintEligible_{false};
  unsigned hintTimer_{0};
  /** 已处理过的复位次数：增加了说明机器刚复位过，提示重新显示。 */
  unsigned resetCountSeen_{0};
  /** 鼠标现在按住的按键位，以及指针是否在控件里。 */
  int buttons_{0};
  bool inside_{false};
  /** 机器鼠标使用中：指针在画面框里，以及它上一次在标准帧上的位置（进入后的第一次移动只记位置，不给位移）。 */
  bool overBox_{false};
  std::optional<shared::FramePoint> lastPoint_;
  /** 上一次画出的提示位图的内容，没变就不重画。 */
  struct OverlayKey {
    OverlayState state{OverlayState::Hidden};
    bool keyboardHint{false};
    int width{0};
    int height{0};
    double scale{0};
    [[nodiscard]] bool operator==(const OverlayKey&) const = default;
  };
  OverlayKey overlayKey_;
  bool overlayDrawn_{false};
};

}  // namespace ember::win32::ui
