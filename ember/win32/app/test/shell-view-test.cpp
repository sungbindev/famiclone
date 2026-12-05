/*
 * ------------------------------------------------------------------------
 * 名称：shell-view-test.cpp
 * 说明：外壳界面的测试：底部面板“自动收缩”的豁免范围——点在面板、标题栏、独立小窗口弹层
 *       （菜单、时间轴、通知、悬停提示）与系统栏的面板按钮上都不收缩，点空白处才收缩；
 *       状态项的多帧图标换帧只改图标、不重建系统栏。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-30
 * 备注：用真实的 ShellController 加运行模块做模型，界面用控件库的离屏根容器。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <vector>

#include "logic/runtime/runtime-controller.hpp"
#include "logic/runtime/runtime-module.hpp"
#include "logic/shell/shell-controller.hpp"
#include "logic/shell/shell-module.hpp"
#include "rujian/ui/progress-bar.hpp"
#include "rujian/ui/root.hpp"
#include "support/fakes.hpp"
#include "ui/shell/main-window-view.hpp"
#include "ui/shell/shell-view.hpp"

namespace {

using namespace ember::win32;
using nlohmann::json;
using rujian::ui::Point;
using rujian::ui::Rect;

/** 固定区域的弹层。 */
class BoxLayer final : public rujian::ui::Widget {
 public:
  explicit BoxLayer(Rect box) : box_(box) {}
  void arrangeBox() { arrange(box_); }

 private:
  Rect box_;
};

/** 只含一个多帧图标状态项的模块（相当于打印机打印中）。 */
contracts::ShellModule animatedModule() {
  contracts::ShellModule module;
  module.name = "animated";
  contracts::ShellStatusItemDefinition item;
  item.id = "animated.printer";
  item.alignEnd = true;
  item.view = []() -> std::optional<contracts::ShellStatusItemView> {
    contracts::ShellStatusItemView view;
    view.icons = {contracts::ShellIcon::PrinterFeed1, contracts::ShellIcon::PrinterFeed2, contracts::ShellIcon::PrinterFeed3};
    return view;
  };
  module.statusItems.push_back(item);
  return module;
}

/** 只含一个标题栏项的模块：有进度时只显示进度条，百分比在悬停提示里，没有时不显示。 */
contracts::ShellModule progressModule(const std::optional<double>& progress) {
  contracts::ShellModule module;
  module.name = "progress";
  contracts::ShellTitleBarItemDefinition item;
  item.id = "progress.download";
  item.view = [&progress]() -> std::optional<contracts::ShellTitleBarItemView> {
    if (!progress) return std::nullopt;
    return contracts::ShellTitleBarItemView{std::string(), "正在下载 " + std::to_string(static_cast<int>(*progress * 100)) + "%", progress};
  };
  module.titleBarItems.push_back(std::move(item));
  return module;
}

/** 在控件树里找第一个进度条。 */
const rujian::ui::ProgressBar* findProgressBar(const rujian::ui::Widget& parent) {
  for (const auto& child : parent.children()) {
    if (const auto* bar = dynamic_cast<const rujian::ui::ProgressBar*>(child.get())) return bar;
    if (const auto* found = findProgressBar(*child)) return found;
  }
  return nullptr;
}

std::vector<contracts::ShellModule> sceneModules(logic::RuntimeController& controller, const contracts::ShellStateService& state, bool animated, const std::optional<double>* titleProgress) {
  std::vector<contracts::ShellModule> modules{logic::createShellModule(state), logic::createRuntimeModule(controller)};
  if (animated) modules.push_back(animatedModule());
  if (titleProgress != nullptr) modules.push_back(progressModule(*titleProgress));
  return modules;
}

struct Scene {
  /** 标题栏进度项要读的进度，要比外壳活得久，所以声明在最前面。 */
  std::optional<double> titleProgress;
  test::FakeCoreGateway core;
  test::FakeBroker broker{core};
  test::FakeShellState state;
  test::FakeShellApi shellApi;
  logic::RuntimeController controller{broker, core, state};
  test::FakeShellWindow window;
  test::FakeShellDialogs dialogs;
  test::FakeNotifier notifier;
  test::FakeDroppedFiles dropped;
  test::FakeShellTimer timer;
  logic::ShellController shell;
  rujian::ui::Root root{rujian::ui::ThemeName::Dark, 1.0};
  ui::MainWindowView* view{nullptr};
  std::unique_ptr<ui::ShellView> shellView;

  explicit Scene(bool animated = false, bool titleItem = false) : shell(logic::buildShellRegistry(sceneModules(controller, state, animated, titleItem ? &titleProgress : nullptr)), window, dialogs, notifier, state, dropped, timer) {
    core.replies["runtime.status"] = [](const json&) { return contracts::CoreReply::success(json{{"power", "off"}, {"mode", "paused"}, {"frame", 0}, {"cycles", 0}, {"speed", 1}, {"mouse", false}}); };
    core.replies["machines.list"] = [](const json&) { return contracts::CoreReply::success(json{{"machines", json::array()}}); };
    core.replies["cartridges.recent"] = [](const json&) { return contracts::CoreReply::success(json{{"items", json::array()}}); };
    core.replies["output.setVolume"] = [](const json&) { return contracts::CoreReply::success(json{{"volume", 80}, {"muted", false}}); };
    core.replies["preferences.list"] = [](const json&) { return contracts::CoreReply::success(json{{"settings", json::array()}}); };
    core.replies["input.getFamilyKeyboard"] = [](const json&) { return contracts::CoreReply::success(json{{"connected", false}}); };
    controller.attach(shellApi);
    shell.attachModules();
    auto created = std::make_unique<ui::MainWindowView>("EMBER");
    view = created.get();
    root.setContent(std::move(created));
    root.layout({800, 600});
    shellView = std::make_unique<ui::ShellView>(root, *view, shell, [](std::function<void()> task) { task(); });
    shellView->setPanelContent("runtime.panel", [] { return std::make_unique<rujian::ui::Widget>(); });
    shellView->refresh();
  }

  void openPanel() {
    shell.togglePanel("runtime.panel");
    ASSERT_TRUE(shell.openPanel().has_value());
    ASSERT_TRUE(shell.openPanel()->autoCollapseOn);
  }
};

TEST(ShellView, ClickingBlankSpaceCollapsesTheAutoCollapsePanel) {
  Scene s;
  s.openPanel();
  s.shellView->handleMouseDown(Point{400, 300});
  EXPECT_FALSE(s.shell.openPanel().has_value()) << "点空白处收缩";
}

TEST(ShellView, ClickingThePanelOrTitleBarDoesNotCollapseIt) {
  Scene s;
  s.openPanel();
  const Rect panel = s.view->frame().bottomRegion()->bounds();
  s.shellView->handleMouseDown(Point{panel.x + 10, panel.y + 5});
  EXPECT_TRUE(s.shell.openPanel().has_value());
  s.shellView->handleMouseDown(Point{400, 10});
  EXPECT_TRUE(s.shell.openPanel().has_value()) << "标题栏（含菜单）不算面板之外";
}

TEST(ShellView, ClickingAFloatingLayerDoesNotCollapseThePanel) {
  Scene s;
  s.openPanel();
  // 独立小窗口弹层（时间轴、菜单、通知、提示都走这条路）：点在上面不算点在面板之外
  BoxLayer layer(Rect{300, 200, 120, 60});
  s.root.showLayer(&layer, [](rujian::ui::Widget*) {}, true);
  layer.arrangeBox();
  s.shellView->handleMouseDown(Point{350, 220});
  EXPECT_TRUE(s.shell.openPanel().has_value());
  // 弹层之外的空白处仍收缩
  s.shellView->handleMouseDown(Point{400, 400});
  EXPECT_FALSE(s.shell.openPanel().has_value());
  s.root.hideLayer(&layer);
}

TEST(ShellView, ClickingThePanelButtonDoesNotCollapseThePanel) {
  Scene s;
  s.openPanel();
  // 系统栏左侧的面板按钮：点它是切换面板，不算点在面板之外
  const auto& buttons = s.view->frame().statusBar()->children();
  ASSERT_FALSE(buttons.empty());
  const Rect button = buttons.front()->bounds();
  s.shellView->handleMouseDown(Point{button.x + button.width / 2, button.y + button.height / 2});
  EXPECT_TRUE(s.shell.openPanel().has_value());
}

TEST(ShellView, TheTitleBarShowsAProgressBarWhileAnItemHasProgressAndRemovesItAfterwards) {
  Scene s(false, true);
  EXPECT_EQ(findProgressBar(s.view->titleBar()), nullptr) << "没有进度时标题栏里没有进度条";
  s.titleProgress = 0.4;
  s.shellView->refresh();
  const auto* bar = findProgressBar(s.view->titleBar());
  ASSERT_NE(bar, nullptr);
  EXPECT_DOUBLE_EQ(bar->value(), 0.4);
  ASSERT_TRUE(bar->tooltip().has_value());
  s.titleProgress = 0.7;
  s.shellView->refresh();
  const auto* same = findProgressBar(s.view->titleBar());
  EXPECT_EQ(same, bar) << "进度变化时原地更新，不重建（重建会打断悬停提示）";
  EXPECT_DOUBLE_EQ(same->value(), 0.7);
  s.titleProgress.reset();
  s.shellView->refresh();
  EXPECT_EQ(findProgressBar(s.view->titleBar()), nullptr) << "进度结束后进度条消失";
}

TEST(ShellView, TheIconAnimationAdvancesWithoutRebuildingTheStatusBar) {
  Scene s(true);
  ASSERT_EQ(s.root.pendingTimers().size(), 1U) << "多帧图标的状态项启动换帧定时器";
  std::vector<const rujian::ui::Widget*> before;
  for (const auto& child : s.view->frame().statusBar()->children()) before.push_back(child.get());
  ASSERT_FALSE(before.empty());
  s.root.fireTimer(s.root.pendingTimers()[0]);
  const auto& after = s.view->frame().statusBar()->children();
  ASSERT_EQ(after.size(), before.size());
  for (std::size_t index = 0; index < after.size(); ++index) {
    EXPECT_EQ(after[index].get(), before[index]) << "换帧只改图标，系统栏的项不重建（重建会打断按下与悬停提示）";
    EXPECT_GT(after[index]->bounds().width, 0.0);
  }
  EXPECT_EQ(s.root.pendingTimers().size(), 1U) << "换帧后接着登记下一次";
}

}  // namespace