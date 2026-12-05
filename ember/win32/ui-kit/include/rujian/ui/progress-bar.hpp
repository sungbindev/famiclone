/*
 * ------------------------------------------------------------------------
 * 名称：progress-bar.hpp
 * 说明：进度条控件：一条圆角轨道，左边按进度比例用强调色填充，只显示不响应操作。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-05
 * 备注：Ember 自己的控件，网页版组件库里没有对应的组件；轨道的高度与颜色取自滑块的轨道令牌
 *       （轨道高度、强调色、轨道底色），控件本身高 16，轨道画在中间（为了鼠标容易指到它）；
 *       宽度默认 48，可以另设；不可聚焦，不在 Tab 顺序里。
 * ------------------------------------------------------------------------
 */

#pragma once

#include "rujian/ui/widget.hpp"

namespace rujian::ui {

/** 进度条。 */
class ProgressBar : public Widget {
 public:
  ProgressBar() = default;

  /** 设置进度（0 到 1），超出范围时取最近的端点。 */
  void setValue(double value);
  [[nodiscard]] double value() const { return value_; }
  /** 设置宽度（逻辑像素）；0 表示用默认宽度。 */
  void setPreferredWidth(double width);

  [[nodiscard]] Size measure(Size available) override;
  [[nodiscard]] bool stretchesWidth() const override { return false; }
  [[nodiscard]] bool stretchesHeight() const override { return false; }
  void paint(Canvas& canvas) override;

 private:
  double value_{0};
  double preferredWidth_{0};
};

}  // namespace rujian::ui
