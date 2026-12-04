/*
 * ------------------------------------------------------------------------
 * 名称：screen-overlay-view.cpp
 * 说明：画面提示的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：尺寸取 rujian-ui-kit 的令牌：图标 32、间距 8（space-md）、标题 16（font-size-display）加粗 600、说明 11（font-size-caption）。
 * ------------------------------------------------------------------------
 */

#include "ui/runtime/screen-overlay-view.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "rujian/ui/canvas.hpp"

namespace ember::win32::ui {

namespace {

using rujian::ui::Color;
using rujian::ui::Rect;
using rujian::ui::TextStyle;
using rujian::ui::VerticalAlign;

constexpr double kIconSize = 32;
constexpr double kGapMd = 8;
constexpr double kGapSm = 6;
constexpr double kDisplayFontSize = 16;
constexpr double kCaptionFontSize = 11;
constexpr int kStrongWeight = 600;
constexpr double kIconStroke = 1.0;
/** 提示框的内边距：水平 space-md，垂直 space-sm。 */
constexpr double kPanelPaddingX = kGapMd;
constexpr double kPanelPaddingY = kGapSm;

const Color kText = Color::rgba(235, 235, 235);
const Color kBlack = Color::rgba(0, 0, 0);
/** 暂停时的半透明底色：黑色，不透明度 0.55。 */
const Color kPausedFill = Color::rgba(0, 0, 0, 140);
/** 提示框的底色：黑色，不透明度 0.5，下面是模糊后的画面（毛玻璃）。 */
const Color kGlassFill = Color::rgba(0, 0, 0, 128);

constexpr const char* kKeyboardHint = "键盘已被机器独占，仅 Ctrl、Alt 组合快捷键有效";
constexpr const char* kMouseHint = "点击捕获鼠标，双击右键释放";

TextStyle textStyle(double size, int weight) {
  TextStyle style;
  style.fontSize = size;
  style.fontWeight = weight;
  style.color = kText;
  style.lineHeight = 0;
  style.wrap = false;
  return style;
}

}  // namespace

void ScreenOverlayView::paint(rujian::ui::Canvas& canvas) {
  if (state_ != OverlayState::Hidden) paintState(canvas);
  paintPanels(canvas);
}

void ScreenOverlayView::paintState(rujian::ui::Canvas& canvas) const {
  const Rect area = bounds();
  const bool blank = state_ != OverlayState::Paused;
  canvas.fillRect(area, blank ? kBlack : kPausedFill);

  const char* title = state_ == OverlayState::NotPoweredOn ? "未开机" : (state_ == OverlayState::PoweredOff ? "已断电" : "已暂停");
  const auto icon = state_ == OverlayState::Paused ? rujian::ui::IconId::PlayerPause : rujian::ui::IconId::Power;
  const TextStyle titleStyle = textStyle(kDisplayFontSize, kStrongWeight);
  const TextStyle captionStyle = textStyle(kCaptionFontSize, 400);
  const auto measure = [this](const std::string& text, const TextStyle& style) { return host()->measureText(text, style, 0); };

  const auto titleSize = measure(title, titleStyle);
  double contentHeight = kIconSize + kGapMd + titleSize.height;
  std::string caption;
  if (state_ == OverlayState::PoweredOff) caption = "点系统栏的“运行”，按“开机”，或按 Ctrl+F9";
  double captionHeight = 0;
  if (!caption.empty()) {
    captionHeight = measure(caption, captionStyle).height;
    contentHeight += kGapMd + captionHeight;
  }

  double y = area.y + (area.height - contentHeight) / 2;
  canvas.drawIcon(icon, Rect{area.x + (area.width - kIconSize) / 2, y, kIconSize, kIconSize}, kText, kIconStroke);
  y += kIconSize + kGapMd;
  canvas.drawText(title, Rect{area.x, y, area.width, titleSize.height}, [&] {
    TextStyle centered = titleStyle;
    centered.align = rujian::ui::TextAlign::Center;
    return centered;
  }(), VerticalAlign::Top);
  y += titleSize.height;
  if (!caption.empty()) {
    y += kGapMd;
    TextStyle centered = captionStyle;
    centered.align = rujian::ui::TextAlign::Center;
    canvas.drawText(caption, Rect{area.x, y, area.width, captionHeight}, centered, VerticalAlign::Top);
  }
}

std::vector<ScreenOverlayView::PanelBox> ScreenOverlayView::layoutPanels() const {
  std::vector<std::string> texts = padHints_;
  if (keyboardHint_) texts.push_back(kKeyboardHint);
  if (mouseHint_) texts.push_back(kMouseHint);
  const Rect area = bounds();
  TextStyle style = textStyle(kDisplayFontSize, 400);
  style.wrap = true;
  // 窗口很小时文字换行，不超出画面
  const double maxTextWidth = std::max(0.0, area.width - 2 * (kGapMd + kPanelPaddingX));
  std::vector<PanelBox> boxes;
  // 从最下面的框开始往上排，每条提示一个框、与右下角对齐
  double bottom = area.bottom() - kGapMd;
  for (auto it = texts.rbegin(); it != texts.rend(); ++it) {
    const rujian::ui::TextMetrics size = host()->measureText(*it, style, maxTextWidth);
    const double width = size.width + 2 * kPanelPaddingX;
    const double height = size.height + 2 * kPanelPaddingY;
    boxes.push_back({Rect{area.right() - kGapMd - width, bottom - height, width, height}, *it, size});
    bottom -= height + kGapSm;
  }
  std::reverse(boxes.begin(), boxes.end());
  return boxes;
}

std::vector<Rect> ScreenOverlayView::glassRects() const {
  std::vector<Rect> rects;
  for (const PanelBox& panel : layoutPanels()) rects.push_back(panel.box);
  return rects;
}

void ScreenOverlayView::paintPanels(rujian::ui::Canvas& canvas) const {
  TextStyle style = textStyle(kDisplayFontSize, 400);
  style.wrap = true;
  for (const PanelBox& panel : layoutPanels()) {
    canvas.drawBox(panel.box, rujian::ui::BoxStyle{.fill = kGlassFill, .radius = kCornerRadius});
    canvas.drawText(panel.text, Rect{panel.box.x + kPanelPaddingX, panel.box.y + kPanelPaddingY, panel.size.width + 1, panel.size.height}, style, VerticalAlign::Top);
  }
}

}  // namespace ember::win32::ui
