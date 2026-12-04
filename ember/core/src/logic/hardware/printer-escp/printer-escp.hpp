/*
 * ------------------------------------------------------------------------
 * 名称：printer-escp.hpp
 * 说明：虚拟针式打印机模块（Epson ESC/P 子集）：接在并口上，
 *       收到的字节被画成 A4 的黑白页，输出给输出方（保存成图片），不连接真实打印机。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-15
 * 备注：命令：ESC @ 复位并开始一页、ESC * 选点密度并打印位图、
 *       ESC K、L、Y、Z 固定密度的位图、ESC 3 与 ESC A 设置行距、ESC 0、1、2 固定行距、
 *       ESC J 进纸、ESC P、M、g 选字距、ESC < 打印头回左端、ESC $ 与 ESC \ 横向定位、
 *       SI 与 DC2 开关窄体字、BS、HT、CR、LF（下移一个行距，同时打印头回左端）、FF；
 *       可打印字符（$20-$7E）用内置的 8×8 字模放大后打印，字距默认 10 字符/英寸；
 *       其余命令只按参数个数读完后忽略，不会把参数当成文字；
 *       收到数据时没有页就开一页（不要求先有 ESC @）；
 *       页面：A4，按 720 点/英寸画成 5952x8416 像素的 1 位图，左边距 216、上边距 346 像素；
 *       位置都以 720 点/英寸的像素计：打印头 x、y 是像素数，位图每列、每根针、每个字符
 *       都按真实间距落在页上，同一点位置上黑点是圆形、相邻的点互相重叠：
 *       24 针机针距 1/180 英寸（8 针位图 1/60 英寸）、点径约 0.19 毫米，
 *       9 针机针距 1/72 英寸、点径约 0.30 毫米，所以两种机器打出来的粗细与点的形状不同；
 *       位图结束后打印头停在最后一列的右边，不自动回左端，要用 CR 或 LF 回去；
 *       输出时机：收到 FF；复位线出现上升沿；复位（断电或硬复位）；一段时间（120 秒，
 *       主时钟计）没有收到数据或控制线变化；写满一页（先输出再开新页）；控制方要求立即输出；
 *       页上没有任何点时不输出；
 *       数据在 writeData 时就被打印机收下：
 *       6576 的芯片写 $4025 时自动产生选通，选通线的电平只用来重新计时；
 *       状态线：始终联机、不忙、不缺纸、不出错，应答为高；
 *       型号：每次访问都按输出方给出的用户选择（PrinterOutput::model）
 *       工作：“不接”时状态线与 NullParallelPort 相同、
 *       收到的字节与控制线变化都不理会；9 针机不认 24 针的 ESC * 密度（命令与数据都丢弃），
 *       行距以 1/216 英寸计、ESC A 以 1/72 英寸计；
 *       24 针机两种密度都认，行距以 1/180 英寸计、ESC A 以 1/60 英寸计，
 *       不认识的 ESC * 密度按 180 点/英寸的 24 针画；
 *       其他：没有任何对话框；长度为 0 的位图命令什么也不画；写满一页先输出再开新页，
 *       不丢弃超出的点。
 * ------------------------------------------------------------------------
 */

#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "contracts/hardware/parallel-port.hpp"
#include "contracts/hardware/printer-output.hpp"
#include "contracts/hardware/scheduler.hpp"

namespace ember::logic::hardware {

/** 虚拟针式打印机。 */
class PrinterEscp final : public contracts::hardware::ParallelPort, public contracts::hardware::PrinterControl, public contracts::hardware::EventListener {
 public:
  /** 页面每英寸的像素数。 */
  static constexpr int DOTS_PER_INCH = 720;
  /** 页宽（像素，A4 的 8.27 英寸）。 */
  static constexpr int PAGE_WIDTH = 5952;
  /** 页高（像素，A4 的 11.69 英寸）。 */
  static constexpr int PAGE_HEIGHT = 8416;
  /** 左边距（像素，0.3 英寸）。 */
  static constexpr int LEFT_MARGIN = 216;
  /** 上边距（像素，约 0.48 英寸）。 */
  static constexpr int TOP_MARGIN = 346;
  /** 默认行距（像素，1/6 英寸）。 */
  static constexpr int DEFAULT_LINE_SPACE = 120;
  /** 默认字符宽度（像素，10 字符/英寸）。 */
  static constexpr int DEFAULT_CELL_WIDTH = 72;

  /**
   * @param scheduler 调度器，没有数据的超时靠它的事件。
   * @param output 输出方，必须活到本对象销毁。
   * @param timeoutTicks 没有数据多久之后输出当前页（主时钟周期数）。
   */
  PrinterEscp(contracts::hardware::Scheduler& scheduler, contracts::hardware::PrinterOutput& output, contracts::hardware::MasterTime timeoutTicks);

  ~PrinterEscp() override;

  PrinterEscp(const PrinterEscp&) = delete;
  PrinterEscp& operator=(const PrinterEscp&) = delete;

  /* ParallelPort */
  void writeData(std::uint8_t value) override;
  void setStrobeN(bool high) override;
  void setSelectPrinterN(bool high) override;
  void setLineFeedN(bool high) override;
  void setReset(bool high) override;
  [[nodiscard]] bool ack() const override { return true; }
  [[nodiscard]] bool paperOut() const override { return !attached(); }
  [[nodiscard]] bool select() const override { return true; }
  [[nodiscard]] bool error() const override { return false; }
  [[nodiscard]] bool busyN() const override { return attached(); }
  void reset() override;
  [[nodiscard]] bool attached() const override { return output_.model() != contracts::hardware::PrinterModel::None; }

  /* PrinterControl */
  [[nodiscard]] bool pageHasContent() const override { return pageOpen_ && hasInk_; }
  [[nodiscard]] std::uint64_t pagesOutput() const override { return pagesOutput_; }
  void flushPage() override;

  /* EventListener */
  void onEvent(contracts::hardware::MasterTime when, std::uint32_t tag) override;

  /** 是否有一页正在画（收到过数据或 ESC @ 而没有输出）。 */
  [[nodiscard]] bool pageOpen() const { return pageOpen_; }
  /** 打开后回车同时下移一个行距（有的驱动程序不发换行，靠回车让纸前进），复位不改它。 */
  void setAutoLineFeed(bool on) { autoLineFeed_ = on; }

 private:
  /** 数据流的状态。 */
  enum class State : std::uint8_t { Idle, Esc, Param, Bitmap, Skip, TabList };

  /** 一页的画笔状态。 */
  struct Pen {
    /** 打印头的位置：离左边距、上边距的像素数。 */
    int x{0};
    int y{0};
    /** 行距（像素）。 */
    int lineSpace{DEFAULT_LINE_SPACE};
    /** 位图：相邻两列的间距（像素）、相邻两根针的间距（像素）、每列的针数（8 或 24）。 */
    int columnStep{12};
    int pinStep{10};
    int pins{8};
    /** 位图一列里已经读了几个字节。 */
    int byteInColumn{0};
    /** 字符宽度（像素，不含窄体字的缩放）与窄体字开关。 */
    int cellWidth{DEFAULT_CELL_WIDTH};
    bool condensed{false};
  };

  void process(std::uint8_t value);
  void processControl(std::uint8_t value);
  void processEsc(std::uint8_t command);
  void executeParams();
  void startBitmap(int dpiX, int pinStep, int pins, std::size_t columns);
  void drawBits(std::uint8_t data);
  void printCharacter(std::uint8_t character);
  [[nodiscard]] int characterWidth() const;
  void dot(int centerX, int centerY);
  void fillRun(int row, int first, int last);
  void openPage();
  /** 输出当前页（有内容时）并关闭它。 */
  void closePage();
  /** 竖直位置前进 units 个像素；超出页底时先输出再开新页。 */
  void advance(int pixels);
  /** 把行距、字距这类设置恢复成默认值（ESC @）。 */
  void resetModes();
  void restartTimeout();
  void cancelTimeout();
  /** 用户选的是 24 针机。 */
  [[nodiscard]] bool twentyFourPin() const { return output_.model() == contracts::hardware::PrinterModel::TwentyFourPin; }
  /** 行距、进纸的单位换算成像素：24 针机 1/180 英寸，9 针机 1/216 英寸。 */
  [[nodiscard]] int unitsToPixels(int units) const { return twentyFourPin() ? units * 4 : (units * 10 + 1) / 3; }

  contracts::hardware::Scheduler& scheduler_;
  contracts::hardware::PrinterOutput& output_;
  contracts::hardware::MasterTime timeoutTicks_;
  contracts::hardware::EventId timeoutEvent_{contracts::hardware::NO_EVENT};

  State state_{State::Idle};
  std::uint8_t escCommand_{0};
  /** 位图或要跳过的数据还剩几个字节。 */
  std::size_t dataLength_{0};
  /** 制表位列表的字节数（防止无结束符时一直读下去）。 */
  std::size_t tabListLength_{0};
  std::array<std::uint8_t, 3> params_{};
  std::size_t paramCount_{0};
  std::size_t paramLength_{0};
  Pen pen_;
  bool resetLine_{false};

  bool pageOpen_{false};
  bool autoLineFeed_{false};
  bool hasInk_{false};
  std::uint64_t pagesOutput_{0};
  /** 页面位图：每行 PAGE_WIDTH / 8 字节，高位在左，1 表示黑点；没有页时为空。 */
  std::vector<std::uint8_t> bits_;
};

}  /* namespace ember::logic::hardware */
