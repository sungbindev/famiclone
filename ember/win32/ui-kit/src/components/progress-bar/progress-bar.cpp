/*
 * ------------------------------------------------------------------------
 * 名称：progress-bar.cpp
 * 说明：进度条控件的实现，尺寸与颜色取自生成的令牌。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-05
 * 备注：填充边缘落在进度比例处，与滑块的轨道一样用对齐像素的裁剪分两次画，
 *       每个设备像素要么是强调色要么是轨道底色。
 * ------------------------------------------------------------------------
 */

#include "rujian/ui/progress-bar.hpp"

#include <algorithm>

#include "base/theme-tokens.hpp"

namespace rujian::ui {

namespace {

/** 默认宽度与控件高度（逐像素）：轨道只有 4 高，控件更高是为了鼠标容易指到它以显示悬停提示。 */
constexpr double kDefaultWidth = 96.0;
constexpr double kHeight = 16.0;

}  // namespace

void ProgressBar::setValue(double value) {
  const double next = std::clamp(value, 0.0, 1.0);
  if (next == value_) return;
  value_ = next;
  invalidate();
}

void ProgressBar::setPreferredWidth(double width) {
  if (preferredWidth_ == width) return;
  preferredWidth_ = width;
  invalidate();
}

Size ProgressBar::measure(Size /*available*/) { return Size{preferredWidth_ > 0 ? preferredWidth_ : kDefaultWidth, kHeight}; }

void ProgressBar::paint(Canvas& canvas) {
  const auto& colors = themeTokens(host()->theme());
  const Rect box = bounds();
  const Rect track{box.x, box.y + (box.height - tokens::slider_track_height) / 2.0, box.width, tokens::slider_track_height};
  const double radius = track.height / 2.0;
  const double edge = track.x + track.width * value_;
  canvas.pushClip(Rect{track.x, track.y, edge - track.x, track.height});
  canvas.drawBox(track, BoxStyle{.fill = colors.accent, .radius = radius});
  canvas.popClip();
  canvas.pushClip(Rect{edge, track.y, track.right() - edge, track.height});
  canvas.drawBox(track, BoxStyle{.fill = colors.slider_track_bg, .radius = radius});
  canvas.popClip();
}

}  // namespace rujian::ui
