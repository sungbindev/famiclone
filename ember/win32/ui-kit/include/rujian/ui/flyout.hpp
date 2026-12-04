/*
 * ------------------------------------------------------------------------
 * 名称：flyout.hpp
 * 说明：弹出面板：点击触发器（如系统栏里的一项）
 *       后在它上方弹出的小窗口，里面放任意控件（开关、单选组、按钮、文字等），
 *       用来就地查看与操作一组设置，不用打开对话框。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：这是本控件库自己的控件，网页版没有；外框、底色、
 *       阴影与圆角取菜单弹层的令牌，内边距取页面边距令牌。
 *       弹层经 Host::showLayer 显示成独立小窗口（定位边界是 Host::layerViewport），
 *       由调用方拥有，用 open 打开：
 *       在锚点上方、右边与锚点对齐，上方放不下时放到下方；
 *       打开时取得键盘焦点，Tab 与 Shift+Tab 在面板里的控件之间循环；
 *       按 Esc 或在面板之外按下鼠标时关闭，但在 owner（打开它的控件）
 *       上按下不关闭，由 owner 自己决定是否再次打开；窗口大小变化时关闭；
 *       关闭后焦点还给打开前的控件（焦点已经被别处抢走时不动）。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <functional>
#include <memory>

#include "rujian/ui/widget.hpp"

namespace rujian::ui {

/** 弹出面板。 */
class Flyout final : public Widget {
 public:
  Flyout();
  ~Flyout() override;

  /** 设置内容（替换已有的）。 */
  void setContent(std::unique_ptr<Widget> content);
  /** 内容；没有设置时为空。 */
  [[nodiscard]] Widget* content() const { return content_; }
  /** 内容的宽度（逻辑像素，不含内边距与边框），默认 320；内容按这个宽度度量高度。 */
  void setContentWidth(double width);
  /** 面板关闭后回调（包括 Esc、点击面板之外与窗口大小变化引起的关闭，不包括调用 close 时）。 */
  void setOnClosed(std::function<void()> handler) { onClosed_ = std::move(handler); }

  /**
   * 作为独立小窗口打开，并取得键盘焦点。
   * @param owner 打开它的控件，必须已挂到窗口上；在它或它的后代上按下鼠标不关闭面板。
   * @param anchor 锚点区域（窗口坐标）。
   */
  void open(Widget& owner, const Rect& anchor);
  /** 关闭；没有打开时无效。 */
  void close();
  [[nodiscard]] bool isOpen() const { return open_; }
  /** 换打开它的控件（触发器被重建时用），面板的位置不变。 */
  void setOwner(Widget& owner) { owner_ = &owner; }
  /** 内容的高度变了之后，按打开时的锚点重新摆放。 */
  void reposition();

  [[nodiscard]] Size measure(Size available) override;
  void arrange(const Rect& bounds) override;
  [[nodiscard]] bool focusable() const override { return true; }
  [[nodiscard]] bool tabStop() const override { return false; }
  void paint(Canvas& canvas) override;
  bool onKeyDown(const KeyEvent& event) override;

 private:
  /** 按锚点与弹层可用范围摆放。 */
  void place();
  /** 外框的宽度（对齐到设备像素）。 */
  [[nodiscard]] double border() const;
  /** 把焦点移到面板里的下一个（backward 为真时是上一个）可以用 Tab 切换的控件。 */
  void moveFocus(bool backward);
  /** 关闭并告知调用方。 */
  void dismiss();

  Widget* content_{nullptr};
  double contentWidth_{320};
  std::function<void()> onClosed_;
  Widget* owner_{nullptr};
  /** 打开前有键盘焦点的控件；关闭时把焦点还给它。 */
  Widget* previous_{nullptr};
  Rect anchor_{};
  bool open_{false};
};

}  // namespace rujian::ui
