/*
 * ------------------------------------------------------------------------
 * 名称：shell-view-test.cpp
 * 说明：外壳界面的测试：底部面板“自动收缩”的豁免范围——点在面板、标题栏、独立小窗口弹层
 *       （菜单、时间轴、通知、悬停提示）与系统栏的面板按钮上都不收缩，点空白处才收缩。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-30
 * 备注：用真实的 ShellController 加运行模块做模型，界面用控件库的离屏根容器。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <memory>

#include "logic/runtime/runtime-controller.hpp"
#include "logic/runtime/runtime-module.hpp"
#include "logic/shell/shell-controller.hpp"
#include "logic/shell/shell-module.hpp"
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

struct Scene {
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
  logic::ShellController shell{logic::buildShellRegistry({logic::createShellModule(), logic::createRuntimeModule(controller)}), window, dialogs, notifier, state, dropped, timer};
  rujian::ui::Root root{rujian::ui::ThemeName::Dark, 1.0};
  ui::MainWindowView* view{nullptr};
  std::unique_ptr<ui::ShellView> shellView;

  Scene() {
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

}  // namespace