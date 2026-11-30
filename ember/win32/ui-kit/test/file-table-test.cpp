/*
 * ------------------------------------------------------------------------
 * 名称：file-table-test.cpp
 * 说明：文件列表控件的测试：点击/Ctrl/Shift 选中规则、右键选中与清空、setRows 保留选中、行内重命名提交与取消、行定位。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-30
 * 备注：无。
 * ------------------------------------------------------------------------
 */

#include "rujian/ui/file-table.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "rujian/ui/root.hpp"
#include "rujian/ui/text-input.hpp"

using namespace rujian::ui;

namespace {

constexpr int kVkReturn = 0x0D;

FileTableRow row(const std::string& id, const std::string& name, bool folder = false) {
  FileTableRow r;
  r.id = id;
  r.folder = folder;
  r.cells = {name, "1 KB"};
  return r;
}

/** 三行的表：a.dsk、b.dsk、目录 c，放在 400x200 的根里。 */
struct Scene {
  Root root{ThemeName::Dark, 1.0};
  FileTable* table{nullptr};

  Scene() {
    auto t = std::make_unique<FileTable>();
    table = t.get();
    table->setColumns({FileTableColumn{"名称", 200, false}, FileTableColumn{"大小", 100, true}});
    table->setRows({row("a", "a.dsk"), row("b", "b.dsk"), row("c", "c", true)});
    root.setContent(std::move(t));
    root.layout(Size{400, 200});
  }

  [[nodiscard]] Point center(const std::string& id) const {
    const Rect r = table->rowRect(id);
    return Point{r.x + r.width / 2, r.y + r.height / 2};
  }

  void click(Point p, unsigned modifiers = 0, MouseButton button = MouseButton::Left) {
    root.mouseMove(p, modifiers);
    root.mouseDown(p, button, modifiers);
    root.mouseUp(p, button, modifiers);
  }
};

TEST(FileTable, ClickSelectsOneCtrlAddsShiftExtends) {
  Scene s;
  s.click(s.center("a"));
  EXPECT_EQ(s.table->selectedIds(), std::vector<std::string>{"a"});

  // Ctrl+点击另一行：增减选区
  s.click(s.center("b"), kModifierCtrl);
  EXPECT_EQ(s.table->selectedIds(), (std::vector<std::string>{"a", "b"}));

  // Shift+点击第三行：从锚点（上一步 Ctrl+点击的 b）到 c 的范围
  s.click(s.center("c"), kModifierShift);
  EXPECT_EQ(s.table->selectedIds(), (std::vector<std::string>{"b", "c"}));

  // 点在已选中的行上且没拖动：松开时收成只选这一行
  s.click(s.center("b"));
  EXPECT_EQ(s.table->selectedIds(), std::vector<std::string>{"b"});
}

TEST(FileTable, RightClickSelectsUnselectedRowAndBlankClears) {
  Scene s;
  s.click(s.center("a"));
  // 右键点在没选中的行上：先选中它
  s.click(s.center("c"), 0, MouseButton::Right);
  EXPECT_EQ(s.table->selectedIds(), std::vector<std::string>{"c"});
  // 右键点在空白处：清空选择
  s.click(Point{200, 195}, 0, MouseButton::Right);
  EXPECT_TRUE(s.table->selectedIds().empty());
}

TEST(FileTable, SetRowsKeepsSurvivingSelectionAndDropsGone) {
  Scene s;
  s.table->setSelection({"a", "b"});
  // 重新设置行：b 还在保持选中，a 没了被去掉，新行 d 不选中
  s.table->setRows({row("b", "b.dsk"), row("d", "d.dsk")});
  EXPECT_EQ(s.table->selectedIds(), std::vector<std::string>{"b"});
}

TEST(FileTable, RenameCommitsChangedNameAndSkipsUnchanged) {
  Scene s;
  std::vector<std::pair<std::string, std::string>> renames;
  s.table->setOnRename([&](const std::string& id, const std::string& name) { renames.emplace_back(id, name); });

  s.table->beginRename("a");
  EXPECT_TRUE(s.table->renaming());
  // 焦点在行内输入框上；改名后回车提交
  auto* editor = dynamic_cast<TextInput*>(s.root.focusedWidget());
  ASSERT_NE(editor, nullptr);
  editor->setValue("renamed.dsk");
  s.root.keyDown(kVkReturn, 0, false);
  EXPECT_FALSE(s.table->renaming());
  ASSERT_EQ(renames.size(), 1u);
  EXPECT_EQ(renames[0].first, "a");
  EXPECT_EQ(renames[0].second, "renamed.dsk");

  // 名称没变：不触发回调
  s.table->beginRename("b");
  s.root.keyDown(kVkReturn, 0, false);
  EXPECT_EQ(renames.size(), 1u);
}

TEST(FileTable, CancelRenameDoesNotCommit) {
  Scene s;
  bool renamed = false;
  s.table->setOnRename([&](const std::string&, const std::string&) { renamed = true; });
  s.table->beginRename("a");
  auto* editor = dynamic_cast<TextInput*>(s.root.focusedWidget());
  ASSERT_NE(editor, nullptr);
  editor->setValue("changed.dsk");
  s.table->cancelRename();
  EXPECT_FALSE(s.table->renaming());
  EXPECT_FALSE(renamed);
}

TEST(FileTable, RowIdAtAndRowRectLocateRows) {
  Scene s;
  const auto at = s.table->rowIdAt(s.center("b"));
  ASSERT_TRUE(at.has_value());
  EXPECT_EQ(*at, "b");
  // 不存在的行返回空区域
  EXPECT_EQ(s.table->rowRect("nope"), Rect{});
  EXPECT_GT(s.table->rowRect("a").height, 0);
}

}  // namespace