/*
 * ------------------------------------------------------------------------
 * 名称：printer-popup-content.cpp
 * 说明：打印机面板内容的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：标题的字号与字重同底部面板的标题（13 号半粗）。
 * ------------------------------------------------------------------------
 */

#include "ui/media/printer-popup-content.hpp"

#include <memory>
#include <string>

#include "rujian/ui/layout.hpp"

namespace ember::win32::ui {

namespace {

constexpr double kTitleFontSize = 13;
constexpr int kTitleFontWeight = 600;

/** 分段单选的三个选项，值与核心 media.printerSetModel 的 model 一致。 */
constexpr const char* kNone = "none";
constexpr const char* kNinePin = "pins9";
constexpr const char* kTwentyFourPin = "pins24";

}  // namespace

PrinterPopupContent::PrinterPopupContent(contracts::MediaModel& model) : model_(model) {
  auto stack = std::make_unique<rujian::ui::Stack>();

  auto title = std::make_unique<rujian::ui::Label>("打印机");
  title->setFontSize(kTitleFontSize);
  title->setFontWeight(kTitleFontWeight);
  title->setWrap(false);
  stack->addChild(std::move(title));

  auto choice = std::make_unique<rujian::ui::RadioGroup>();
  choice->setOptions({{kNone, "不接"}, {kNinePin, "9 针"}, {kTwentyFourPin, "24 针"}});
  choice->setOnChange([this](const std::string& value) { model_.setPrinterModel(value); });
  choice_ = static_cast<rujian::ui::RadioGroup*>(stack->addChild(std::move(choice)));

  auto wide = std::make_unique<rujian::ui::Checkbox>("宽行纸（136 列）");
  wide->setTooltip("只有 24 针打印机认宽行纸；从下一张纸起生效");
  wide->setOnChange([this](bool on) { model_.setPrinterWide(on); });
  wide_ = static_cast<rujian::ui::Checkbox*>(stack->addChild(std::move(wide)));

  // 文字都不换行，内容变化时面板高度不变
  auto state = std::make_unique<rujian::ui::Label>("");
  state->setWrap(false);
  state_ = static_cast<rujian::ui::Label*>(stack->addChild(std::move(state)));
  auto pages = std::make_unique<rujian::ui::Label>("");
  pages->setWrap(false);
  pages->setMuted(true);
  pages_ = static_cast<rujian::ui::Label*>(stack->addChild(std::move(pages)));
  auto lastFile = std::make_unique<rujian::ui::Label>("");
  lastFile->setWrap(false);
  lastFile->setMuted(true);
  lastFile_ = static_cast<rujian::ui::Label*>(stack->addChild(std::move(lastFile)));

  auto actions = std::make_unique<rujian::ui::Actions>();
  auto eject = std::make_unique<rujian::ui::Button>("退纸");
  eject->setVariant(rujian::ui::ButtonVariant::Primary);
  eject->setTooltip("输出纸上的全部内容，之后从新的一张纸开始打印");
  eject->setOnClick([this] { model_.ejectPaper(); });
  eject_ = static_cast<rujian::ui::Button*>(actions->addChild(std::move(eject)));
  auto directory = std::make_unique<rujian::ui::Button>("打开图片目录");
  directory->setOnClick([this] { model_.openPrinterDirectory(); });
  directory_ = static_cast<rujian::ui::Button*>(actions->addChild(std::move(directory)));
  stack->addChild(std::move(actions));

  stack_ = addChild(std::move(stack));
  refresh();
  unsubscribe_ = model_.subscribe([this] { refresh(); });
}

PrinterPopupContent::~PrinterPopupContent() {
  if (unsubscribe_) unsubscribe_();
}

rujian::ui::Size PrinterPopupContent::measure(rujian::ui::Size available) { return stack_->measure(available); }

void PrinterPopupContent::arrange(const rujian::ui::Rect& bounds) {
  setBounds(bounds);
  stack_->arrange(bounds);
}

void PrinterPopupContent::refresh() {
  const contracts::MediaPrinterView view = model_.view().printer;
  choice_->setValue(view.model);
  wide_->setChecked(view.wide);
  wide_->setEnabled(view.canChooseWide);
  state_->setText("状态：" + view.state);
  pages_->setText(view.pages);
  lastFile_->setText(view.lastFile);
  eject_->setEnabled(view.canEject);
}

}  // namespace ember::win32::ui
