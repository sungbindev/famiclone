/*
 * ------------------------------------------------------------------------
 * 名称：screen-widget.hpp
 * 说明：显示区里的运行画面：在显示区里居中放一个按显示比例缩放的画面框（不变形，剩余的地方是页面底色），画面框里是 Direct3D 画面子窗口；可聚焦，持有焦点（且窗口在前台）时采集键盘（学习机与接入 Family BASIC 键盘时独占，经典 FC 不独占）；采集鼠标并交给输入端口；按状态叠上提示位图。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：规则见 docs/05-界面.md 第 2、7 节：
 *       画面框的显示宽高比固定为标准帧（256x240）在当前画面比例下的显示宽高比（默认 128:105；关闭“显示全部 240 行”时按 256x224 计算），尽量放大；窗口最外圈的边框（自绘的或系统画的）盖在客户区上面，非全屏时画面框左右各避开一个边框宽度；全屏且首选项“全屏时的画面”为“拉伸铺满”时，画面框铺满整个显示区、不保持比例；
 *       点击画面捕获鼠标（首选项“点击画面捕获鼠标”，且机器带鼠标）：
 *       第一次点击只用来捕获，不把这次按下送给机器；没有捕获时鼠标不进画面；
 *       捕获期间核心确认机器没有鼠标光标（程序换成 DOS、游戏）就自动释放；
 *       双击右键释放；捕获时送一次没有位移的移动、释放时送“离开”，核心据此知道鼠标是否接通
 *       （插在手柄插座上的鼠标只在接通期间占用插座）；
 *       开启且机器在运行或暂停时，画面右下角显示“点击捕获鼠标，双击右键释放”提示框；
 *       键盘独占时另有一个“键盘已被机器独占，仅 Ctrl、Alt 组合快捷键有效”提示框；
 *       两个提示 4 秒后一起消失，机器断电、重新开机或复位后再次显示；
 *       手柄口被设备占用时，最上面另有常驻的提示框（如“手柄 1 已被打印机占用”），占用解除时消失；
 *       不画键盘焦点框（画面区持有焦点才能把按键转给机器）。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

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

  /** 窗口是否在前台：不在前台时关闭键盘采集与鼠标捕获。 */
  void setWindowActive(bool active);
  /** 窗口是否全屏：全屏且首选项选了“拉伸铺满”时，画面框铺满整个显示区。 */
  void setFullScreen(bool fullScreen);
  /** 窗口最外圈边框的宽度（逻辑像素，0 表示没有）：画面框左右避开它，不压在边框下面。 */
  void setEdgeBorder(double width);
  /**
   * 画面框左右避开的宽度（逻辑像素）：边框宽度向上取整到设备像素。系统画的边框随显示缩放四舍五入（1.5 倍是 2 像素），
   * 自绘的向下取整，向上取整在两种情况下都盖不到画面。
   */
  [[nodiscard]] static double edgeInset(double border, double scale);
  /** 把键盘焦点交给画面区（操作结束后键盘才能继续控制游戏）。 */
  void focusScreen();
  /** 画面子窗口此刻的矩形（设备像素，测试用）。 */
  [[nodiscard]] const shared::ScreenRect& deviceRect() const { return deviceRect_; }
  /** 鼠标捕获与键盘独占的提示此刻是否显示（测试用）。 */
  [[nodiscard]] bool captureHintShown() const { return mouseHintShown_; }
  [[nodiscard]] bool keyboardHintShown() const { return keyboardHintShown_; }
  [[nodiscard]] bool mouseCaptured() const { return mouseCaptured_; }

  [[nodiscard]] rujian::ui::Size measure(rujian::ui::Size available) override { return available; }
  void arrange(const rujian::ui::Rect& bounds) override;
  void paint(rujian::ui::Canvas& canvas) override;
  [[nodiscard]] bool focusable() const override { return true; }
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
  void releaseMouse();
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
  /** 窗口边框的宽度（逻辑像素）。 */
  double edgeBorder_{0};
  contracts::KeyboardMode keyboardMode_{contracts::KeyboardMode::Off};
  bool mouseCaptured_{false};
  /** 鼠标捕获与键盘独占的提示：是否显示、上一次是否满足显示条件，以及共用的计时器（两个提示一起消失）。 */
  bool mouseHintShown_{false};
  bool mouseHintEligible_{false};
  bool keyboardHintShown_{false};
  bool keyboardHintEligible_{false};
  unsigned hintTimer_{0};
  /** 已处理过的复位次数：增加了说明机器刚复位过，提示重新显示。 */
  unsigned resetCountSeen_{0};
  /** 鼠标现在按住的按键位，以及指针是否在画面里。 */
  int buttons_{0};
  bool inside_{false};
  /** 上一次画出的提示位图的内容，没变就不重画。 */
  struct OverlayKey {
    OverlayState state{OverlayState::Hidden};
    bool mouseHint{false};
    bool keyboardHint{false};
    std::vector<std::string> padHints;
    int width{0};
    int height{0};
    double scale{0};
    [[nodiscard]] bool operator==(const OverlayKey&) const = default;
  };
  OverlayKey overlayKey_;
  bool overlayDrawn_{false};
};

}  // namespace ember::win32::ui
