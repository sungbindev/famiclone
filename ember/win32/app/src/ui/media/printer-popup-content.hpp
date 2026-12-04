/*
 * ------------------------------------------------------------------------
 * 名称：printer-popup-content.hpp
 * 说明：系统栏打印机项的弹出面板内容：标题“打印机”，
 *       打印机的分段单选（不接、9 针、24 针），宽行纸开关（只有 24 针时可用），
 *       状态（未接、空闲、打印中、停在撕纸位置、打印完成）、
 *       已输出的页数与最近一页的文件名（各占一行，不换行，面板高度不变），
 *       底部的“退纸”按钮（纸上有内容时可用）与“打开图片目录”按钮。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-12-04
 * 备注：规则见 docs/05-界面.md 第 4.3 节；文字与可用状态来自模型，
 *       模型变化时同步（打印机的状态在运行期间由控制器定时读取，这里不另外读取）；
 *       面板关闭时内容销毁、取消订阅。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <functional>

#include "contracts/media/media-model.hpp"
#include "rujian/ui/button.hpp"
#include "rujian/ui/checkbox.hpp"
#include "rujian/ui/label.hpp"
#include "rujian/ui/radio-group.hpp"
#include "rujian/ui/widget.hpp"

namespace ember::win32::ui {

/** 打印机面板的内容。 */
class PrinterPopupContent final : public rujian::ui::Widget {
 public:
  /** @param model 介质模块的模型，必须比本控件活得久。 */
  explicit PrinterPopupContent(contracts::MediaModel& model);
  ~PrinterPopupContent() override;

  [[nodiscard]] rujian::ui::Size measure(rujian::ui::Size available) override;
  void arrange(const rujian::ui::Rect& bounds) override;

  /** 面板里的控件（测试用）。 */
  [[nodiscard]] rujian::ui::RadioGroup& modelChoice() { return *choice_; }
  [[nodiscard]] rujian::ui::Checkbox& wideSwitch() { return *wide_; }
  [[nodiscard]] rujian::ui::Label& stateText() { return *state_; }
  [[nodiscard]] rujian::ui::Label& pagesText() { return *pages_; }
  [[nodiscard]] rujian::ui::Label& lastFileText() { return *lastFile_; }
  [[nodiscard]] rujian::ui::Button& ejectButton() { return *eject_; }
  [[nodiscard]] rujian::ui::Button& directoryButton() { return *directory_; }

 private:
  void refresh();

  contracts::MediaModel& model_;
  rujian::ui::Widget* stack_{nullptr};
  rujian::ui::RadioGroup* choice_{nullptr};
  rujian::ui::Checkbox* wide_{nullptr};
  rujian::ui::Label* state_{nullptr};
  rujian::ui::Label* pages_{nullptr};
  rujian::ui::Label* lastFile_{nullptr};
  rujian::ui::Button* eject_{nullptr};
  rujian::ui::Button* directory_{nullptr};
  std::function<void()> unsubscribe_;
};

}  // namespace ember::win32::ui
