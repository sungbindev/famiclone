/*
 * ------------------------------------------------------------------------
 * 名称：media-rules.cpp
 * 说明：介质模块纯规则的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：无。
 * ------------------------------------------------------------------------
 */

#include "logic/media/media-rules.hpp"

#include <algorithm>
#include <cmath>

#include "shared/shell-state/shell-state.hpp"

namespace ember::win32::logic {

namespace {

/** 面板里至少列出的软驱数；软驱 A 一直存在，还没读到状态时也先列出，按钮置灰。 */
constexpr int kMinFloppyDrives = 1;

std::string stringOf(const nlohmann::json& object, const char* key) {
  const auto found = object.find(key);
  return found != object.end() && found->is_string() ? found->get<std::string>() : std::string();
}

bool boolOf(const nlohmann::json& object, const char* key) {
  const auto found = object.find(key);
  return found != object.end() && found->is_boolean() && found->get<bool>();
}

double numberOf(const nlohmann::json& object, const char* key) {
  const auto found = object.find(key);
  return found != object.end() && found->is_number() ? found->get<double>() : 0.0;
}

/** 把秒数写成“分:秒”，超过 1 小时写成“时:分:秒”。 */
std::string clockText(double seconds) {
  const long total = static_cast<long>(std::floor(std::max(0.0, seconds)));
  const long hours = total / 3600;
  const long minutes = (total % 3600) / 60;
  const std::string rest = (total % 60 < 10 ? "0" : "") + std::to_string(total % 60);
  if (hours > 0) return std::to_string(hours) + ":" + (minutes < 10 ? "0" : "") + std::to_string(minutes) + ":" + rest;
  return std::to_string(minutes) + ":" + rest;
}

/** 时间轴是否可用：里面有磁带且不在录音（录音时不能定位）。 */
bool tapeTimelineAvailable(const std::optional<TapeState>& tape) { return tape && tape->loaded && tape->mode != TapeMode::Recording; }

}  // namespace

std::vector<FloppyState> parseFloppies(const nlohmann::json& result) {
  std::vector<FloppyState> floppies;
  const auto list = result.is_object() ? result.find("drives") : result.end();
  if (!result.is_object() || list == result.end() || !list->is_array()) return floppies;
  for (const auto& item : *list) {
    if (!item.is_object() || !item.contains("drive") || !item["drive"].is_number_integer()) continue;
    FloppyState floppy;
    floppy.drive = item["drive"].get<int>();
    floppy.inserted = boolOf(item, "inserted");
    floppy.fileName = stringOf(item, "fileName");
    floppy.writeProtected = boolOf(item, "writeProtected");
    floppy.modified = boolOf(item, "modified");
    floppy.cylinder = static_cast<int>(numberOf(item, "cylinder"));
    floppy.motor = boolOf(item, "motor");
    floppies.push_back(std::move(floppy));
  }
  std::sort(floppies.begin(), floppies.end(), [](const FloppyState& a, const FloppyState& b) { return a.drive < b.drive; });
  return floppies;
}

std::optional<TapeState> parseTape(const nlohmann::json& status) {
  if (!status.is_object() || !status.contains("mode")) return std::nullopt;
  TapeState tape;
  tape.connected = boolOf(status, "connected");
  tape.loaded = boolOf(status, "loaded");
  tape.fileName = stringOf(status, "fileName");
  const std::string mode = stringOf(status, "mode");
  tape.mode = mode == "playing" ? TapeMode::Playing : mode == "recording" ? TapeMode::Recording : TapeMode::Stopped;
  tape.position = numberOf(status, "position");
  tape.duration = numberOf(status, "duration");
  tape.serial = static_cast<std::int64_t>(numberOf(status, "serial"));
  return tape;
}

std::optional<TimelineState> parseTimeline(const nlohmann::json& result) {
  const auto found = result.is_object() ? result.find("timeline") : result.end();
  if (!result.is_object() || found == result.end() || !found->is_object() || !found->contains("state")) return std::nullopt;
  const nlohmann::json& timeline = *found;
  TimelineState state;
  state.serial = static_cast<std::int64_t>(numberOf(timeline, "serial"));
  const std::string mode = stringOf(timeline, "state");
  state.mode = mode == "analyzing" ? TimelineMode::Analyzing : mode == "ready" ? TimelineMode::Ready : mode == "failed" ? TimelineMode::Failed : TimelineMode::None;
  state.progress = numberOf(timeline, "progress");
  state.duration = numberOf(timeline, "duration");
  state.step = numberOf(timeline, "step");
  const auto peaks = timeline.find("peaks");
  if (peaks != timeline.end() && peaks->is_array()) {
    state.peaks.reserve(peaks->size());
    for (const auto& item : *peaks) state.peaks.push_back(static_cast<std::uint8_t>(item.is_number() ? std::clamp(item.get<int>(), 0, 100) : 0));
  }
  const auto blanks = timeline.find("blanks");
  if (blanks != timeline.end() && blanks->is_array()) {
    for (const auto& item : *blanks) {
      if (item.is_object()) state.blanks.emplace_back(numberOf(item, "start"), numberOf(item, "end"));
    }
  }
  return state;
}

std::optional<PrinterState> parsePrinter(const nlohmann::json& result) {
  const auto status = result.is_object() ? result.find("status") : result.end();
  if (!result.is_object() || status == result.end() || !status->is_object()) return std::nullopt;
  PrinterState printer;
  const std::string state = stringOf(*status, "state");
  if (stringOf(*status, "model") == shared::kNoPrinter) printer.mode = PrinterMode::Detached;
  else if (state == "printing") printer.mode = PrinterMode::Printing;
  else if (state == "waiting") printer.mode = PrinterMode::Waiting;
  else if (state == "done") printer.mode = PrinterMode::Done;
  printer.hasContent = boolOf(*status, "hasContent");
  printer.pages = static_cast<std::int64_t>(numberOf(*status, "pages"));
  printer.lastFile = stringOf(*status, "lastFile");
  return printer;
}

std::string driveLabel(int drive) { return std::string(1, static_cast<char>('A' + drive)); }

std::string diskText(const std::optional<FloppyState>& floppy) {
  if (!floppy || !floppy->inserted) return "空";
  return floppy->fileName + (floppy->modified ? "（有未保存的修改）" : "");
}

std::string floppyStateText(const std::optional<FloppyState>& floppy) {
  if (!floppy || !floppy->inserted) return "无盘片";
  return floppy->motor ? "读写中（磁道 " + std::to_string(floppy->cylinder) + "）" : "空闲";
}

std::string printerStateText(const std::optional<PrinterMode>& printer) {
  switch (printer.value_or(PrinterMode::Idle)) {
    case PrinterMode::Printing: return "打印中";
    case PrinterMode::Waiting: return "停在撕纸位置";
    case PrinterMode::Done: return "打印完成";
    case PrinterMode::Detached: return "未接";
    case PrinterMode::Idle: break;
  }
  return "空闲";
}

std::string printerTitleText(const std::string& model, const std::optional<PrinterMode>& printer) {
  if (printer == PrinterMode::Detached || model == shared::kNoPrinter) return "打印机：未接";
  const std::string pins = model == shared::kNinePinPrinter ? "9 针" : "24 针";
  return "打印机：" + pins + "（" + printerStateText(printer) + "）";
}

contracts::MediaPrinterView buildPrinterView(const std::string& model, const std::string& paper, const std::optional<PrinterState>& printer) {
  contracts::MediaPrinterView view;
  view.model = model;
  view.wide = paper == shared::kWidePaper;
  view.canChooseWide = model == shared::kTwentyFourPinPrinter;
  const bool attached = model != shared::kNoPrinter;
  view.state = printerStateText(attached ? (printer ? std::optional<PrinterMode>(printer->mode) : std::nullopt) : std::optional<PrinterMode>(PrinterMode::Detached));
  view.pages = printer && printer->pages > 0 ? "已输出 " + std::to_string(printer->pages) + " 页" : std::string("还没有输出");
  view.lastFile = "最近一页：" + (printer && !printer->lastFile.empty() ? printer->lastFile : std::string("—"));
  view.canEject = attached && printer && printer->hasContent;
  return view;
}

std::string tapeNameText(const std::optional<TapeState>& tape) { return tape && tape->loaded ? tape->fileName : std::string("空"); }

std::string tapeStateText(const std::optional<TapeState>& tape) {
  if (!tape || !tape->loaded) return "无磁带";
  switch (tape->mode) {
    case TapeMode::Playing: return "播放中";
    case TapeMode::Recording: return "录音中";
    case TapeMode::Stopped: break;
  }
  return "已停止";
}

std::string tapePositionText(const std::optional<TapeState>& tape) {
  if (!tape || !tape->loaded) return "—";
  return tape->duration > 0 ? clockText(tape->position) + " / " + clockText(tape->duration) : clockText(tape->position);
}

FloppyAvailability floppyAvailability(const std::optional<FloppyState>& floppy) {
  if (!floppy) return {};
  return {true, floppy->inserted, floppy->inserted};
}

TapeAvailability tapeAvailability(const std::optional<TapeState>& tape) {
  if (!tape) return {};
  const bool stopped = tape->mode == TapeMode::Stopped;
  return {tape->loaded, !tape->loaded || (tape->connected && stopped), tape->connected && stopped, !stopped};
}

contracts::MediaView buildMediaView(const std::vector<FloppyState>& floppies, const std::optional<TapeState>& tape, const contracts::MediaPrinterView& printer,
                                    const contracts::MediaExpansionRow& expansion) {
  contracts::MediaView view;
  const int count = std::max(kMinFloppyDrives, floppies.empty() ? 0 : floppies.back().drive + 1);
  for (int drive = 0; drive < count; ++drive) {
    const auto found = std::find_if(floppies.begin(), floppies.end(), [drive](const FloppyState& item) { return item.drive == drive; });
    const std::optional<FloppyState> floppy = found == floppies.end() ? std::nullopt : std::optional<FloppyState>(*found);
    const FloppyAvailability available = floppyAvailability(floppy);
    contracts::MediaFloppyRow row;
    row.drive = drive;
    row.label = "软驱 " + driveLabel(drive);
    row.disk = diskText(floppy);
    row.state = floppyStateText(floppy);
    row.writeProtected = floppy && floppy->writeProtected;
    row.canWriteProtect = available.writeProtect;
    row.canInsert = available.insert;
    row.canEject = available.eject;
    view.floppies.push_back(std::move(row));
  }
  const TapeAvailability available = tapeAvailability(tape);
  view.tape = {tapeNameText(tape), tapePositionText(tape), tapeStateText(tape), available.eject, available.play, available.record, available.stop, tapeTimelineAvailable(tape)};
  view.printer = printer;
  view.expansion = expansion;
  if (expansion.slots == 0) {
    view.expansion.text = "不支持";
  } else if (!expansion.z80Available && !expansion.hanziAvailable) {
    view.expansion.text = "暂无可用扩展卡";
  } else {
    view.expansion.text.clear();
  }
  return view;
}

bool timelineNeedsRefresh(const std::optional<TapeState>& tape, const std::optional<TimelineState>& timeline) {
  if (!tape || !tape->loaded) return false;
  return !timeline || timeline->serial != tape->serial || timeline->mode == TimelineMode::Analyzing;
}

contracts::MediaTimelineView buildTimelineView(const std::optional<TapeState>& tape, const std::optional<TimelineState>& timeline) {
  contracts::MediaTimelineView view;
  view.available = tapeTimelineAvailable(tape);
  if (!view.available) return view;
  const bool matching = timeline && timeline->serial == tape->serial;
  view.position = tape->position;
  view.duration = tape->duration > 0 ? tape->duration : (matching && timeline->mode == TimelineMode::Ready ? timeline->duration : 0.0);
  view.serial = tape->serial;
  if (matching && timeline->mode == TimelineMode::Ready) {
    view.ready = true;
    view.step = timeline->step;
    view.peaks = timeline->peaks;
    for (const auto& [start, end] : timeline->blanks) view.blanks.push_back({start, end});
  } else if (matching && timeline->mode == TimelineMode::Failed) {
    view.notice = "无法分析这盘磁带的声音";
  } else {
    const double progress = matching && timeline->mode == TimelineMode::Analyzing ? std::clamp(timeline->progress, 0.0, 1.0) : 0.0;
    view.notice = "分析中 " + std::to_string(static_cast<int>(std::floor(progress * 100))) + "%";
  }
  return view;
}

}  // namespace ember::win32::logic
