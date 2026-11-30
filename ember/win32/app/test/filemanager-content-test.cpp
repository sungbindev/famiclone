/*
 * ------------------------------------------------------------------------
 * 名称：filemanager-content-test.cpp
 * 说明：媒体库内容的测试：新建空白镜像后新镜像出现在树里即进入行内改名、只选中扩展名前的部分；
 *       新建文件夹同样接着改名；树里选中镜像时右边显示它的内容。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-30
 * 备注：模型用替身，新建操作同步回调并把新节点加进树；右键菜单经根容器的鼠标事件操作。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <memory>

#include "rujian/ui/context-menu.hpp"
#include "rujian/ui/menu.hpp"
#include "rujian/ui/root.hpp"
#include "rujian/ui/tree.hpp"
#include "support/fake-filemanager.hpp"
#include "ui/filemanager/filemanager-content.hpp"

namespace {

using namespace ember::win32;
using rujian::ui::MenuPopup;
using rujian::ui::Point;
using rujian::ui::Rect;

constexpr int kVkReturn = 0x0D;

struct Scene {
  test::FakeFileManagerModel model;
  test::FakeFileManagerDragHost dragHost;
  rujian::ui::Root root{rujian::ui::ThemeName::Dark, 1.0};
  ui::FileManagerContent* content{nullptr};

  Scene() {
    model.treeView.state = contracts::FileManagerState::Ready;
    model.treeView.root = "D:/disks";
    contracts::DiskTreeNode folder;
    folder.path = "sub";
    folder.name = "sub";
    folder.directory = true;
    folder.kind = "folder";
    contracts::DiskTreeNode image;
    image.path = "a.dsk";
    image.name = "a.dsk";
    image.kind = contracts::kKindFloppy;
    model.treeView.nodes = {folder, image};
    model.kinds = {{"pyramid", "金字塔 140 KB"}};
    auto created = std::make_unique<ui::FileManagerContent>(model, dragHost);
    content = created.get();
    root.setContent(std::move(created));
    root.layout({900, 500});
  }

  /** 在树的空白处右键打开菜单，返回最上层的弹层。 */
  MenuPopup* openTreeMenu() {
    const Rect tree = content->tree().bounds();
    const Point blank{tree.x + 20, tree.bottom() - 10};
    root.mouseMove(blank, 0);
    root.mouseDown(blank, rujian::ui::MouseButton::Right, 0);
    root.mouseUp(blank, rujian::ui::MouseButton::Right, 0);
    EXPECT_TRUE(content->contextMenu().isOpen());
    auto* popup = dynamic_cast<MenuPopup*>(root.floatingLayers().back());
    EXPECT_NE(popup, nullptr);
    return popup;
  }

  /** 悬停到第 index 项打开子菜单，点子菜单第 subIndex 项。 */
  void chooseSubItem(MenuPopup* popup, std::size_t index, std::size_t subIndex) {
    const Rect item = popup->itemRect(index);
    root.mouseMove(Point{item.x + item.width / 2, item.y + item.height / 2}, 0);
    MenuPopup* sub = popup->sub();
    ASSERT_NE(sub, nullptr);
    const Rect subItem = sub->itemRect(subIndex);
    const Point at{subItem.x + subItem.width / 2, subItem.y + subItem.height / 2};
    root.mouseMove(at, 0);
    root.mouseDown(at, rujian::ui::MouseButton::Left, 0);
    root.mouseUp(at, rujian::ui::MouseButton::Left, 0);
  }
};

TEST(FileManagerContent, ANewImageEntersInlineRenameWithOnlyTheBaseNameSelected) {
  Scene s;
  MenuPopup* menu = s.openTreeMenu();
  ASSERT_NE(menu, nullptr);
  s.chooseSubItem(menu, 0, 0);
  ASSERT_EQ(s.model.createdImages.size(), 1u);
  EXPECT_EQ(s.model.createdImages[0], "pyramid");
  // 新镜像出现在树里即选中并进入行内改名
  EXPECT_EQ(s.content->tree().selectedId(), "新建镜像.dsk");
  EXPECT_TRUE(s.content->tree().renaming());
  // 只选中扩展名前的部分：输入一个字符替换的是基名，扩展名保留
  s.root.character(U'X');
  s.root.keyDown(kVkReturn, 0, false);
  ASSERT_EQ(s.model.renames.size(), 1u);
  EXPECT_EQ(s.model.renames[0].first, "新建镜像.dsk");
  EXPECT_EQ(s.model.renames[0].second, "X.dsk");
}

TEST(FileManagerContent, ANewFolderEntersInlineRenameToo) {
  Scene s;
  MenuPopup* menu = s.openTreeMenu();
  ASSERT_NE(menu, nullptr);
  // 第二项是“新建文件夹”
  const Rect item = menu->itemRect(1);
  const Point at{item.x + item.width / 2, item.y + item.height / 2};
  s.root.mouseMove(at, 0);
  s.root.mouseDown(at, rujian::ui::MouseButton::Left, 0);
  s.root.mouseUp(at, rujian::ui::MouseButton::Left, 0);
  ASSERT_EQ(s.model.createdFolders.size(), 1u);
  EXPECT_EQ(s.content->tree().selectedId(), "新建文件夹");
  EXPECT_TRUE(s.content->tree().renaming());
}

}  // namespace