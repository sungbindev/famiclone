/*
 * ------------------------------------------------------------------------
 * 名称：host-window-test.cpp
 * 说明：窗口宿主的弹层小窗口测试：floating 弹层有自己的分层、不抢焦点的小窗口；
 *       小窗口上的鼠标消息换算成宿主坐标转给同一个根容器；后显示的弹层在上面、悬停不动 Z 序；
 *       宿主窗口移动时通知弹层关闭，没关的立即挪到新位置。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-30
 * 备注：用不显示给用户看的真实窗口，只向它发窗口消息，不移动全局鼠标与键盘焦点。
 * ------------------------------------------------------------------------
 */

#include <gtest/gtest.h>

#include <windows.h>
#include <windowsx.h>

#include <memory>
#include <vector>

#include "rujian/ui/root.hpp"
#include "rujian/ui/window.hpp"

using namespace rujian::ui;

namespace {

/** 画一个纯色盒子、记下按下位置的弹层。 */
class BoxLayer final : public Widget {
 public:
  BoxLayer(Rect box, Color color) : box_(box), color_(color) {}
  void arrangeBox() { arrange(box_); }
  void paint(Canvas& canvas) override { canvas.fillRect(box_, color_); }
  bool onMouseDown(const MouseEvent& event) override {
    presses.push_back(event.position);
    return true;
  }

  std::vector<Point> presses;

 private:
  Rect box_;
  Color color_;
};

/** 把当前线程消息队列里的消息处理完。 */
void pump() {
  MSG message{};
  while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) != FALSE) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
}

struct Scene {
  HostWindow window{HostWindow::Options{L"host-window-test", Size{400, 300}, ThemeName::Dark, nullptr}};
  HWND host{static_cast<HWND>(window.nativeHandle())};

  Scene() {
    window.root().setContent(std::make_unique<Widget>());
    window.show();
    pump();
    redraw();
  }

  ~Scene() { pump(); }

  void redraw() {
    RedrawWindow(host, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    pump();
  }

  /** 宿主客户区里的逻辑坐标换成屏幕坐标。 */
  POINT toScreen(Point logical) {
    POINT point{static_cast<LONG>(logical.x * window.root().scale()), static_cast<LONG>(logical.y * window.root().scale())};
    ClientToScreen(host, &point);
    return point;
  }

  /** 找宿主名下的弹层小窗口：它们是 WS_POPUP 的_owned_窗口，不是子窗口，按归属找。 */
  std::vector<HWND> layerWindows() const {
    std::vector<HWND> result;
    EnumWindows(
        [](HWND found, LPARAM param) -> BOOL {
          auto* out = reinterpret_cast<std::vector<HWND>*>(param);
          wchar_t name[64]{};
          GetClassNameW(found, name, 64);
          if (wcscmp(name, L"RujianUiLayerWindow") == 0) out->push_back(found);
          return TRUE;
        },
        reinterpret_cast<LPARAM>(&result));
    // 只要本宿主名下的（别的测试场景可能也有）
    std::vector<HWND> mine;
    for (HWND found : result) {
      if (GetWindow(found, GW_OWNER) == host) mine.push_back(found);
    }
    return mine;
  }
};

TEST(HostWindow, AFloatingLayerGetsALayeredNoActivateWindowOwnedByTheHost) {
  Scene s;
  BoxLayer layer(Rect{50, 40, 120, 60}, Color::rgba(255, 0, 0));
  s.window.root().showLayer(&layer, [](Widget*) {}, true);
  layer.arrangeBox();
  s.redraw();
  const auto layers = s.layerWindows();
  ASSERT_EQ(layers.size(), 1u);
  const LONG_PTR style = GetWindowLongPtrW(layers[0], GWL_EXSTYLE);
  EXPECT_NE(style & WS_EX_LAYERED, 0);
  EXPECT_NE(style & WS_EX_TOOLWINDOW, 0);
  EXPECT_NE(style & WS_EX_NOACTIVATE, 0);
  EXPECT_EQ(GetWindow(layers[0], GW_OWNER), s.host);
  EXPECT_EQ(SendMessageW(layers[0], WM_MOUSEACTIVATE, reinterpret_cast<WPARAM>(s.host), MAKELPARAM(HTCLIENT, WM_LBUTTONDOWN)), MA_NOACTIVATE);
  // 小窗口盖住弹层盒子（四周还留出阴影的边距）
  RECT box{};
  const POINT topLeft = s.toScreen(Point{50, 40});
  const POINT bottomRight = s.toScreen(Point{170, 100});
  box.left = topLeft.x;
  box.top = topLeft.y;
  box.right = bottomRight.x;
  box.bottom = bottomRight.y;
  RECT actual{};
  GetWindowRect(layers[0], &actual);
  EXPECT_LE(actual.left, box.left);
  EXPECT_LE(actual.top, box.top);
  EXPECT_GE(actual.right, box.right);
  EXPECT_GE(actual.bottom, box.bottom);
  s.window.root().hideLayer(&layer);
  s.redraw();
  EXPECT_TRUE(s.layerWindows().empty()) << "关掉的弹层小窗口移除";
}

TEST(HostWindow, MouseMessagesOnTheLayerWindowReachTheRootInHostCoordinates) {
  Scene s;
  BoxLayer layer(Rect{50, 40, 120, 60}, Color::rgba(255, 0, 0));
  s.window.root().showLayer(&layer, [](Widget*) {}, true);
  layer.arrangeBox();
  s.redraw();
  const auto layers = s.layerWindows();
  ASSERT_EQ(layers.size(), 1u);
  // 盒子中心在宿主客户区的屏幕位置，换成小窗口客户区坐标发过去
  const POINT center = s.toScreen(Point{110, 70});
  POINT client = center;
  MapWindowPoints(nullptr, layers[0], &client, 1);
  SendMessageW(layers[0], WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(client.x, client.y));
  ASSERT_EQ(layer.presses.size(), 1u);
  EXPECT_NEAR(layer.presses[0].x, 110.0, 1.0);
  EXPECT_NEAR(layer.presses[0].y, 70.0, 1.0);
  s.window.root().hideLayer(&layer);
}

TEST(HostWindow, TheLaterLayerIsAboveAndHoveringDoesNotRestack) {
  Scene s;
  BoxLayer first(Rect{50, 40, 120, 60}, Color::rgba(255, 0, 0));
  BoxLayer second(Rect{200, 150, 120, 60}, Color::rgba(0, 255, 0));
  s.window.root().showLayer(&first, [](Widget*) {}, true);
  s.window.root().showLayer(&second, [](Widget*) {}, true);
  first.arrangeBox();
  second.arrangeBox();
  s.redraw();
  const auto layers = s.layerWindows();
  ASSERT_EQ(layers.size(), 2u);
  // 枚举按 Z 序从上到下：后显示的第二个在上面，它的下一个窗口是第一个
  const POINT secondCenter = s.toScreen(Point{260, 180});
  RECT top{};
  GetWindowRect(layers[0], &top);
  EXPECT_TRUE(PtInRect(&top, secondCenter)) << "后显示的弹层在上面";
  EXPECT_EQ(GetWindow(layers[0], GW_HWNDNEXT), layers[1]);
  // 悬停（内容变化不改弹层集合）不重排 Z 序
  SendMessageW(s.host, WM_MOUSEMOVE, 0, MAKELPARAM(60, 50));
  s.redraw();
  EXPECT_EQ(GetWindow(layers[0], GW_HWNDNEXT), layers[1]);
  s.window.root().hideLayer(&second);
  s.window.root().hideLayer(&first);
}

TEST(HostWindow, MovingTheHostDismissesLayersAndMovesTheOnesThatStay) {
  Scene s;
  int dismissed{0};
  BoxLayer closing(Rect{50, 40, 120, 60}, Color::rgba(255, 0, 0));
  BoxLayer staying(Rect{200, 150, 120, 60}, Color::rgba(0, 255, 0));
  s.window.root().showLayer(&closing, [&dismissed](Widget*) { ++dismissed; }, true);
  s.window.root().showLayer(&staying, [](Widget*) {}, true);
  closing.arrangeBox();
  staying.arrangeBox();
  s.redraw();
  const auto layers = s.layerWindows();
  ASSERT_EQ(layers.size(), 2u);
  // 按位置认出没关的那个（staying 在右下）
  const POINT stayingCenter = s.toScreen(Point{260, 180});
  HWND stayingWindow = nullptr;
  for (HWND found : layers) {
    RECT rect{};
    GetWindowRect(found, &rect);
    if (PtInRect(&rect, stayingCenter)) stayingWindow = found;
  }
  ASSERT_NE(stayingWindow, nullptr);
  RECT before{};
  GetWindowRect(stayingWindow, &before);
  RECT hostBefore{};
  GetWindowRect(s.host, &hostBefore);
  // 移动宿主窗口：通知弹层关闭；没关的立即挪到新位置
  SetWindowPos(s.host, nullptr, hostBefore.left + 30, hostBefore.top + 20, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
  pump();
  EXPECT_EQ(dismissed, 1);
  RECT after{};
  GetWindowRect(stayingWindow, &after);
  EXPECT_EQ(after.left - before.left, 30) << "没关的弹层跟着宿主挪动";
  EXPECT_EQ(after.top - before.top, 20);
  s.window.root().hideLayer(&closing);
  s.window.root().hideLayer(&staying);
}

}  // namespace