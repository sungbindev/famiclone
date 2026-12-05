/*
 * ------------------------------------------------------------------------
 * 名称：application.cpp
 * 说明：组装根的实现。
 * 作者：sungbin
 * 邮箱：sungbin@3578.cn
 * 日期：2026-11-19
 * 备注：局部对象按“被依赖的先创建”的顺序声明，退出时按相反顺序销毁：窗口与界面线程最后销毁，核心与请求路由在界面状态服务之前销毁；
 *       主窗口等主题同步完成（最多等 2 秒）再显示，启动时不会先闪一下错误的颜色。
 * ------------------------------------------------------------------------
 */

#include "bootstrap/application.hpp"

#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "bootstrap/dialog-confirmation.hpp"
#include "bootstrap/dialog-host.hpp"
#include "bootstrap/third-party-notices.hpp"
#include "bootstrap/update-apply.hpp"
#include "bootstrap/user-data-move.hpp"
#include "entry/cartridges/cartridge-handlers.hpp"
#include "entry/filemanager/filemanager-handlers.hpp"
#include "entry/machines/machine-handlers.hpp"
#include "entry/main-requests/main-request-router.hpp"
#include "entry/mappers/mapper-handlers.hpp"
#include "entry/media/media-handlers.hpp"
#include "entry/preferences/preference-handlers.hpp"
#include "entry/preferences/theme-sync.hpp"
#include "entry/system/system-handlers.hpp"
#include "infra/core-client/in-process-core-gateway.hpp"
#include "infra/core-client/latest-frame-slot.hpp"
#include "infra/dialogs/remembering-file-dialog.hpp"
#include "infra/input/system-gamepad-reader.hpp"
#include "infra/directories/explorer-directory.hpp"
#include "infra/directories/explorer-directory-opener.hpp"
#include "infra/display/screen-host-adapter.hpp"
#include "infra/dragdrop/ole-disk-drag-host.hpp"
#include "infra/dropped-files/memory-dropped-files-service.hpp"
#include "infra/help/archive-help-site.hpp"
#include "infra/help/local-help-viewer.hpp"
#include "infra/help/unavailable-help-viewer.hpp"
#include "infra/last-directories/file-last-directories-service.hpp"
#include "infra/links/shell-external-links.hpp"
#include "infra/logging/file-error-logger-adapter.hpp"
#include "infra/machines/http-rom-archive.hpp"
#include "infra/plugins/bundled-plugins.hpp"
#include "infra/recent-cartridges/file-recent-cartridges-service.hpp"
#include "infra/resources/zip-archive.hpp"
#include "infra/shell-state/file-shell-state-service.hpp"
#include "infra/updates/engine-app-updater.hpp"
#include "infra/updates/signed-exe-update-engine.hpp"
#include "infra/updates/winhttp-update-transport.hpp"
#include "platform/network/https-client.hpp"
#include "infra/user-data/user-data-location-adapter.hpp"
#include "logic/debug/debug-controller.hpp"
#include "logic/debug/debug-module.hpp"
#include "logic/filemanager/filemanager-controller.hpp"
#include "logic/filemanager/filemanager-module.hpp"
#include "logic/input/input-controller.hpp"
#include "logic/media/media-controller.hpp"
#include "logic/media/media-module.hpp"
#include "logic/input/gamepad-settings-controller.hpp"
#include "logic/input/input-module.hpp"
#include "logic/machines/rom-controller.hpp"
#include "logic/machines/machines-module.hpp"
#include "logic/mappers/mappers-controller.hpp"
#include "logic/mappers/mappers-module.hpp"
#include "logic/preferences/preferences-controller.hpp"
#include "logic/preferences/preferences-module.hpp"
#include "logic/preferences/user-data-controller.hpp"
#include "logic/runtime/runtime-controller.hpp"
#include "logic/runtime/runtime-module.hpp"
#include "logic/shell/shell-controller.hpp"
#include "logic/shell/shell-module.hpp"
#include "logic/system/about-controller.hpp"
#include "logic/system/auto-update-check.hpp"
#include "logic/system/release-notes-prompt.hpp"
#include "logic/system/system-module.hpp"
#include "logic/system/update-controller.hpp"
#include "platform/dialogs/message-box.hpp"
#include "platform/dialogs/system-dialogs.hpp"
#include "platform/dragdrop/file-drag.hpp"
#include "platform/files/directory-access.hpp"
#include "platform/files/json-file-reader.hpp"
#include "platform/files/json-file-store.hpp"
#include "platform/files/known-folders.hpp"
#include "platform/files/user-data-location.hpp"
#include "platform/logging/file-error-logger.hpp"
#include "platform/process/environment.hpp"
#include "platform/process/command-line.hpp"
#include "platform/process/single-instance.hpp"
#include "platform/resources/embedded-archive.hpp"
#include "platform/shell/file-association.hpp"
#include "platform/shell/url-opener.hpp"
#include "platform/text/wide-text.hpp"
#include "platform/theme/system-theme.hpp"
#include "platform/threading/ui-thread.hpp"
#include "platform/window/app-icon.hpp"
#include "platform/window/frameless-frame.hpp"
#include "platform/window/window-modes.hpp"
#include "platform/window/window-placement.hpp"
#include "rujian/ui/window.hpp"
#include "shared/preferences/allow-multiple-instances.hpp"
#include "shared/screen/screen-layout.hpp"
#include "shared/shortcut/shortcut.hpp"
#include "shared/update/update-policy.hpp"
#include "shared/update/update-public-key.hpp"
#include "ui/media/media-panel-content.hpp"
#include "ui/media/printer-popup-content.hpp"
#include "ui/filemanager/filemanager-content.hpp"
#include "ui/input/gamepad-settings-content.hpp"
#include "ui/machines/machines-content.hpp"
#include "ui/machines/rom-version-content.hpp"
#include "ui/mappers/mappers-content.hpp"
#include "ui/preferences/preferences-content.hpp"
#include "ui/runtime/runtime-panel-content.hpp"
#include "ui/runtime/screen-widget.hpp"
#include "ui/shell/app-logo.hpp"
#include "ui/shell/main-window-view.hpp"
#include "ui/shell/shell-view.hpp"
#include "ui/system/about-content.hpp"

namespace ember::win32::bootstrap {

namespace {

/** 应用名：标题栏上显示的名字。 */
constexpr const char* kAppName = "EMBER";
/** 窗口标题（任务栏与系统菜单里的名字）。 */
constexpr const wchar_t* kWindowTitle = L"Ember";
/**
 * 窗口创建时的初始大小（逻辑像素），启动时随即按 kStartScreenSize 重设；
 * 最小尺寸另按画面的 1 倍算。
 */
constexpr double kWindowWidth = 524;
// 高度 = 标题栏 36 + 系统栏 32 + 画面框高（宽 524 按 8:7 像素比即 128:105 算出 431.48），
// 不取整：显示区高度与画面框正好相等，画面上下不留黑边（取整成 500 会多出约 0.5，上下各留一条黑线）
constexpr double kWindowHeight = 36 + 32 + kWindowWidth * 105 / 128;
/** 启动窗口固定的画面倍数，不记忆“设置→画面尺寸”的选择。 */
constexpr int kStartScreenSize = 3;
/** 显示窗口前最多等保存的主题多久（毫秒），核心起不来时不能一直不显示。 */
constexpr unsigned kThemeWaitMilliseconds = 2000;
/** 主进程错误的错误码。 */
constexpr const char* kMainErrorCode = "shell.mainError";
/** 升级地址：自有域名 fcdev.cn（GitHub Pages）下的 updates/ember/windows/（里面有 latest.json 与 Ember-<版本号>.exe）；只写在这里，界面与首选项都不能指定。 */
constexpr const char* kUpdateFeedUrl = "https://fcdev.cn/updates/ember/windows";
/** 环境变量 EMBER_UPDATE_FEED_URL 可以改用别的升级地址（只接受 https 或指向 127.0.0.1 的 http，本地演练升级流程用；签名照常校验，换了地址也无法让程序接受没签名的文件）。 */
constexpr const char* kUpdateFeedOverrideVariable = "EMBER_UPDATE_FEED_URL";
/** ROM 包的下载地址：与升级同域名，仓库的 updates/ember/roms.zip（里面是各机型的 .rom 文件）；只写在这里，界面与首选项都不能指定。 */
constexpr const char* kRomPackUrl = "https://fcdev.cn/updates/ember/roms.zip";
/** 自动检查更新与启动的间隔（毫秒）。 */
constexpr unsigned kAutoUpdateDelayMilliseconds = 5000;
/** 是否开启升级：只有发布配置（npm run package:win）才开启，开发与测试的构建不升级。 */
#ifdef EMBER_APP_UPDATES
constexpr bool kUpdatesEnabled = true;
#else
constexpr bool kUpdatesEnabled = false;
#endif

/** 主题来源转成要显示的主题；跟随系统时读系统设置。 */
rujian::ui::ThemeName resolveTheme(entry::ThemeSource source) {
  switch (source) {
    case entry::ThemeSource::Dark:
      return rujian::ui::ThemeName::Dark;
    case entry::ThemeSource::Light:
      return rujian::ui::ThemeName::Light;
    case entry::ThemeSource::System:
      break;
  }
  return platform::systemUsesLightTheme() ? rujian::ui::ThemeName::Light : rujian::ui::ThemeName::Dark;
}

rujian::ui::TitleBarHit toTitleBarHit(platform::FrameHit hit) {
  switch (hit) {
    case platform::FrameHit::Caption:
      return rujian::ui::TitleBarHit::Caption;
    case platform::FrameHit::Minimize:
      return rujian::ui::TitleBarHit::Minimize;
    case platform::FrameHit::Maximize:
      return rujian::ui::TitleBarHit::Maximize;
    case platform::FrameHit::Close:
      return rujian::ui::TitleBarHit::Close;
    case platform::FrameHit::Client:
      break;
  }
  return rujian::ui::TitleBarHit::Client;
}

platform::FrameHit toFrameHit(rujian::ui::TitleBarHit hit) {
  switch (hit) {
    case rujian::ui::TitleBarHit::Caption:
      return platform::FrameHit::Caption;
    case rujian::ui::TitleBarHit::Minimize:
      return platform::FrameHit::Minimize;
    case rujian::ui::TitleBarHit::Maximize:
      return platform::FrameHit::Maximize;
    case rujian::ui::TitleBarHit::Close:
      return platform::FrameHit::Close;
    case rujian::ui::TitleBarHit::Client:
      break;
  }
  return platform::FrameHit::Client;
}

/** 把窗口提到前面：最小化时先还原。 */
void activateWindow(HWND window) {
  if (window == nullptr) return;
  if (IsIconic(window) != FALSE) ShowWindow(window, SW_RESTORE);
  SetForegroundWindow(window);
}

/** 外壳的三个端口先于主窗口创建，它们的实现（窗口模式、通知）要等窗口与界面创建之后才有，所以用转发器先占位。 */
class ForwardingWindowControl final : public contracts::ShellWindowControl {
 public:
  platform::WindowModes* target{nullptr};
  std::function<void()> onQuit;
  /** 把窗口调成画面为整数倍尺寸的大小；窗口创建后才有值。 */
  std::function<void(int)> onScreenSize;
  /** 设置画面色彩并保存：运行控制器创建后才有值。 */
  std::function<void(shared::ScreenColor)> onScreenColor;
  void toggleFullScreen() override {
    if (target != nullptr) target->toggleFullScreen();
  }
  void toggleAlwaysOnTop() override {
    if (target != nullptr) target->toggleAlwaysOnTop();
  }
  void setScreenSize(int multiple) override {
    if (onScreenSize) onScreenSize(multiple);
  }
  void setScreenColor(shared::ScreenColor color) override {
    if (onScreenColor) onScreenColor(color);
  }
  void quit() override {
    if (onQuit) onQuit();
  }
};

class ForwardingNotifier final : public contracts::ShellNotifier {
 public:
  contracts::ShellNotifier* target{nullptr};
  void notify(const std::string& text, contracts::NotificationLevel level, contracts::NotificationAction action) override {
    if (target != nullptr) target->notify(text, level, std::move(action));
  }
};

/** 外壳的定时器用界面线程的一次性定时器。 */
class UiThreadTimer final : public contracts::ShellTimer {
 public:
  platform::UiThread* target{nullptr};
  unsigned schedule(unsigned milliseconds, std::function<void()> task) override { return target->postDelayed(milliseconds, std::move(task)); }
  void cancel(unsigned id) override { target->cancelDelayed(id); }
};

/** 当前的修饰键（Ctrl、Shift、Alt）。 */
unsigned currentModifiers() {
  unsigned modifiers = 0;
  if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) modifiers |= shared::kShortcutShift;
  if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) modifiers |= shared::kShortcutCtrl;
  if ((GetKeyState(VK_MENU) & 0x8000) != 0) modifiers |= shared::kShortcutAlt;
  return modifiers;
}

}  // namespace

int runApplication(const shared::LaunchArguments& launch) {
  // 移动用户数据的运行方式：只做移动并重新启动，不打开窗口
  if (launch.moveUserData) return runUserDataMove(launch);
  // 应用升级的运行方式：暂存的新程序覆盖旧程序并启动它，不打开窗口
  if (launch.applyUpdateTarget) return runUpdateApply(launch);

  // 用户数据目录：启动参数指定的优先；否则软件所在目录旁有 ember-data 目录时用它，没有就用应用数据目录
  const std::filesystem::path profileDirectory = platform::defaultUserDataDirectory();
  const std::filesystem::path executable = platform::executablePath();
  platform::UserDataResolution resolution = platform::resolveUserDataDirectory(executable.parent_path(), profileDirectory);
  if (launch.userDataDirectory) resolution.directory = platform::pathFromUtf8(*launch.userDataDirectory);
  std::filesystem::path userData = resolution.directory;
  if (userData.empty()) {
    platform::showErrorMessage("Ember", "无法启动：找不到用户数据目录。");
    return 1;
  }
  std::error_code ignored;
  if (const auto absolute = std::filesystem::absolute(userData, ignored); !ignored) userData = absolute;
  resolution.directory = userData;

  platform::UiThread ui;
  /** 主窗口句柄：单实例的通知与文件选择窗口的父窗口都用它，窗口创建后才有值。 */
  HWND mainWindow = nullptr;

  // 单实例：首选项里允许同时运行多个实例时不取锁；这时核心还没启动，所以直接读首选项文件
  const auto preferences = platform::readJsonFile(userData / "config" / "preferences.json");
  /** 打开卡带：核心建好后才有值；双击 .nes 文件时已有实例用它打开后启动进程传来的卡带。 */
  std::function<void(const std::string& path)> openCartridge;
  std::optional<platform::SingleInstance> singleInstance;
  if (!(preferences && shared::readAllowMultipleInstances(*preferences))) {
    singleInstance.emplace(userData, [&mainWindow, &openCartridge](const std::wstring& workingDirectory, const std::wstring& commandLine) {
      activateWindow(mainWindow);
      const shared::LaunchArguments second = shared::parseLaunchArguments(platform::splitCommandLine(commandLine));
      if (!second.cartridgePath || !openCartridge) return;
      // 相对路径按后启动进程的当前目录算
      std::filesystem::path path = platform::pathFromUtf8(*second.cartridgePath);
      if (path.is_relative()) path = std::filesystem::path(workingDirectory) / path;
      openCartridge(platform::pathToUtf8(path));
    });
    switch (singleInstance->acquire()) {
      case platform::SingleInstanceResult::Acquired:
        break;
      case platform::SingleInstanceResult::NotifiedExisting:
        return 0;
      case platform::SingleInstanceResult::InUse:
        platform::showErrorMessage("Ember", "无法启动：这份用户数据正在被另一个 Ember 使用，但它没有响应。请先结束它再启动。");
        return 1;
    }
  }

  platform::FileErrorLogger fileLogger(userData / "logs");
  infra::FileErrorLoggerAdapter logger(fileLogger);
  // 把 .nes 的打开方式登记为本程序（调试会话不动注册表）；登记失败只写日志，不影响使用
  if (!launch.debugPort) {
    if (const std::string error = platform::registerCartridgeAssociation(executable); !error.empty()) {
      logger.write({std::nullopt, kMainErrorCode, error, nlohmann::json{{"source", "fileAssociation"}}});
    }
  }
  /** 文件存储读写出错时写日志。 */
  const auto reportTo = [&logger](const char* source) {
    return [&logger, source](const std::string& message) { logger.write({std::nullopt, kMainErrorCode, message, nlohmann::json{{"source", source}}}); };
  };

  platform::JsonFileStore shellStateStore(userData / "config" / "shell-state.json", ui, reportTo("shellState"));
  infra::FileShellStateService shellState(shellStateStore);
  platform::JsonFileStore recentStore(userData / "config" / "recent-cartridges.json", ui, reportTo("recentCartridges"));
  infra::FileRecentCartridgesService recentCartridges(recentStore);
  platform::JsonFileStore lastDirectoriesStore(userData / "config" / "last-directories.json", ui, reportTo("lastDirectories"));
  infra::FileLastDirectoriesService lastDirectories(lastDirectoriesStore);
  infra::MemoryDroppedFilesService droppedFiles;

  const platform::SystemDialogs systemDialogs([&mainWindow]() -> void* { return mainWindow; });
  infra::RememberingFileDialog fileDialog(systemDialogs, lastDirectories);
  infra::ExplorerDirectory logDirectory(userData / "logs");
  infra::ExplorerDirectory romDirectory(userData / "roms");
  infra::ExplorerDirectoryOpener directoryOpener;
  // 升级：发布配置里、不是调试会话（带 --debug-port 启动）、且软件所在目录能写（新程序要覆盖当前程序）时才支持，否则状态固定是不支持
  infra::WinHttpUpdateTransport updateTransport;
  infra::SignedExeUpdateEngine::Options updateOptions;
  updateOptions.supported = shared::updatesSupported(kUpdatesEnabled, launch.debugPort.has_value(), platform::canCreateFilesIn(executable.parent_path()));
  updateOptions.feedUrl = kUpdateFeedUrl;
  if (const auto override = platform::environmentVariable(kUpdateFeedOverrideVariable); override && platform::isAllowedHttpUrl(*override)) updateOptions.feedUrl = *override;
  while (!updateOptions.feedUrl.empty() && updateOptions.feedUrl.back() == '/') updateOptions.feedUrl.pop_back();
  updateOptions.currentVersion = EMBER_APP_VERSION;
  updateOptions.stagingDirectory = userData / "updates";
  updateOptions.executable = executable;
  updateOptions.publicModulus.assign(std::begin(shared::kUpdatePublicModulus), std::end(shared::kUpdatePublicModulus));
  updateOptions.publicExponent.assign(std::begin(shared::kUpdatePublicExponent), std::end(shared::kUpdatePublicExponent));
  updateOptions.quit = [&mainWindow] {
    if (mainWindow != nullptr) PostMessageW(mainWindow, WM_CLOSE, 0, 0);
  };
  infra::SignedExeUpdateEngine updateEngine(std::move(updateOptions), ui, updateTransport);
  infra::EngineAppUpdater updater(updateEngine, ui);
  // ROM 包经资源包契约开包，zip 实现只在这里创建注入，machines 模块不引用它
  infra::HttpRomArchive romArchive({kRomPackUrl, userData / "roms-download"}, ui,
                                   [](const unsigned char* data, std::size_t size) -> std::unique_ptr<contracts::ResourceArchive> { return std::make_unique<infra::ZipArchive>(data, size); });
  infra::UserDataLocationAdapter userDataLocation(resolution, launch.userDataDirectory.has_value(), executable, profileDirectory);
  infra::ExplorerDirectory userDataDirectory(userData);
  DialogConfirmation confirmation([&mainWindow]() -> void* { return mainWindow; });

  // 随程序嵌进可执行文件的资源包：预装插件释放到用户数据目录下的 bundled-plugins，帮助文档站点由本机服务直接从包里读
  std::unique_ptr<infra::ZipArchive> resources;
  if (const auto embedded = platform::embeddedResourceArchive()) {
    try {
      resources = std::make_unique<infra::ZipArchive>(embedded->data, embedded->size);
    } catch (const std::runtime_error& error) {
      logger.write({std::nullopt, kMainErrorCode, error.what(), nlohmann::json{{"source", "resources"}}});
    }
  }
  std::optional<std::string> bundledPlugins;
  if (resources) {
    const std::filesystem::path bundledDirectory = userData / "bundled-plugins";
    const std::string error = infra::extractBundledPlugins(*resources, bundledDirectory);
    if (!error.empty()) logger.write({std::nullopt, kMainErrorCode, error, nlohmann::json{{"source", "bundledPlugins"}}});
    std::error_code existsError;
    if (std::filesystem::is_directory(bundledDirectory, existsError)) bundledPlugins = platform::pathToUtf8(bundledDirectory);
  }
  // 帮助文档：有资源包时用本机服务加默认浏览器打开，没有时提示不可用
  infra::ShellExternalLinks externalLinks;
  std::unique_ptr<infra::ArchiveHelpSite> helpSite;
  std::unique_ptr<infra::LocalHelpViewer> localHelp;
  if (resources) {
    helpSite = std::make_unique<infra::ArchiveHelpSite>(*resources);
    localHelp = std::make_unique<infra::LocalHelpViewer>(*helpSite, externalLinks, confirmation, platform::defaultBrowserIsInternetExplorer);
  }
  infra::UnavailableHelpViewer noHelp;
  contracts::HelpViewer& help = localHelp ? static_cast<contracts::HelpViewer&>(*localHelp) : noHelp;

  infra::LatestFrameSlot frames(ui);
  infra::InProcessCoreGateway core(infra::InProcessCoreOptions{platform::pathToUtf8(userData), EMBER_APP_VERSION, bundledPlugins, launch.debugPort, launch.debugToken}, ui, frames, logger);

  entry::MainRequestRouter router(core, logger);
  router.add(entry::createCartridgeHandlers({core, fileDialog, droppedFiles, recentCartridges}));
  router.add(entry::createMachineHandlers({core, fileDialog, romDirectory, romArchive, platform::pathToUtf8(userData / "roms")}));
  router.add(entry::createMapperHandlers({core, fileDialog}));
  router.add(entry::createMediaHandlers({core, fileDialog, droppedFiles, directoryOpener}));
  router.add(entry::createFileManagerHandlers({core, fileDialog, droppedFiles, directoryOpener, shellState, recentCartridges}));
  router.add(entry::createPreferenceHandlers({fileDialog}));
  router.add(entry::createSystemHandlers({logDirectory, help, updater}));

  try {
    // 运行与外壳模块：先于主窗口创建，主窗口里的控件销毁时它们还在；画面宿主需要窗口句柄，窗口创建后再创建
    logic::InputController input(core);
    logic::RuntimeController runtime(router, core, shellState);
    logic::MediaController media(router, core, shellState);
    logic::FileManagerController fileManager(router, core, droppedFiles, confirmation);
    infra::OleDiskDragHost diskDragHost;
    logic::PreferencesController preferencesController(router, core);
    logic::RomController romController(router, core);
    logic::UserDataController userDataController(userDataLocation, userDataDirectory, confirmation);
    logic::MappersController mappersController(router, core, confirmation);
    logic::UpdateController updateController(router, updater);
    logic::AboutController aboutController(router, core, externalLinks, bootstrap::thirdPartyNotices(), std::string(EMBER_APP_BUILD_DATE) + " " + EMBER_APP_BUILD_CLOCK);
    infra::SystemGamepadReader gamepadReader;
    logic::GamepadSettingsController gamepadSettings(router, core, gamepadReader);
    logic::DebugController debug(router, core);
    ForwardingWindowControl windowControl;
    windowControl.onScreenColor = [&runtime](shared::ScreenColor color) { runtime.setScreenColor(color); };
    ForwardingNotifier notifier;
    // 边框与阴影：Windows 11 用系统的（圆角、阴影、边框色由 DWM 画），其余系统自绘；环境变量 EMBER_WIN_FRAME=custom 或 system 可以强制选择（开发期验证用）；主窗口与对话框窗口用同一种
    const auto frameChoice = platform::environmentVariable("EMBER_WIN_FRAME");
    const bool customFrame = frameChoice ? *frameChoice == "custom" : platform::FramelessFrame::prefersCustomFrame();
    confirmation.setCustomFrame(customFrame);
    confirmation.setLogo([] { return std::make_unique<ui::AppLogo>(platform::renderAppIcon); });
    DialogHost dialogs([&mainWindow]() -> void* { return mainWindow; }, [&ui](std::function<void()> task) { ui.post(std::move(task)); }, customFrame);
    auto registry = logic::buildShellRegistry({logic::createShellModule(shellState), logic::createRuntimeModule(runtime), logic::createMediaModule(media), logic::createFileManagerModule(fileManager), logic::createDebugModule(debug), logic::createPreferencesModule(preferencesController, userDataController), logic::createInputModule(gamepadSettings), logic::createMachinesModule(romController), logic::createMappersModule(mappersController), logic::createSystemModule(router, updateController, aboutController)});
    dialogs.setDefinitions(registry.dialogs);
    dialogs.setBody(logic::kMachinesDialogId, [&romController] { return std::make_unique<ui::MachinesContent>(romController); }, true);
    dialogs.setBody(logic::kMachineVersionsDialogId, [&romController] { return std::make_unique<ui::RomVersionContent>(romController); }, true);
    dialogs.setBody(logic::kGamepadSettingsDialogId, [&gamepadSettings] { return std::make_unique<ui::GamepadSettingsContent>(gamepadSettings); });
    dialogs.setBody(logic::kFileManagerDialogId, [&fileManager, &diskDragHost] { return std::make_unique<ui::FileManagerContent>(fileManager, diskDragHost); }, true, true);
    // 媒体库窗口：打开后焦点放到资源管理器的树上，展开与收起镜像内容时调整窗口宽度，并把窗口登记成拖放目标（从 Windows 拖入文件、窗口内拖动条目到文件夹上）
    dialogs.setOpenHook(logic::kFileManagerDialogId, [](platform::DialogWindow& window, rujian::ui::Widget& body) -> std::shared_ptr<void> {
      auto* content = static_cast<ui::FileManagerContent*>(&body);
      content->focusInitial();
      content->setOnResizeWindow([&window](double delta) { return window.resizeWidthBy(delta); });
      content->setOnRootChanged([&window](const std::string& root) { window.frame().setTitleDetail(root); });
      platform::DropCallbacks callbacks;
      callbacks.over = [&window, content](platform::DropKind kind, int x, int y) { return content->dragOver(kind == platform::DropKind::Internal, window.clientPointFromScreen(x, y)); };
      callbacks.drop = [&window, content](platform::DropKind kind, int x, int y, const std::vector<std::string>& paths, std::uint64_t) {
        const rujian::ui::Point point = window.clientPointFromScreen(x, y);
        if (kind == platform::DropKind::Internal) content->dropInternal(point);
        else content->dropFiles(point, paths);
      };
      callbacks.leave = [content] { content->dragLeave(); };
      return std::make_shared<platform::FileDropTarget>(window.handle(), std::move(callbacks));
    });
    dialogs.setBody(logic::kMappersDialogId, [&mappersController] { return std::make_unique<ui::MappersContent>(mappersController); }, true);
    dialogs.setBody(
        logic::kAboutDialogId, [&aboutController] { return std::make_unique<ui::AboutContent>(aboutController, std::make_unique<ui::AppLogo>(platform::renderAppIcon)); }, true);
    dialogs.setKeyCapture(logic::kGamepadSettingsDialogId, [&gamepadSettings](const std::string& code) { return gamepadSettings.keyPressed(code); });
    dialogs.setLogo([] { return std::make_unique<ui::AppLogo>(platform::renderAppIcon); });
    UiThreadTimer shellTimer;
    shellTimer.target = &ui;
    logic::ShellController shell(std::move(registry), windowControl, dialogs, notifier, shellState, droppedFiles, shellTimer);
    // 媒体库开着与否记到外壳状态里，下次启动沿用（退出时的 closeAll 不触发这个回调，所以不会被当成用户关闭）；对话框开关后菜单里的勾选要重算
    dialogs.setOnOpenChanged([&shellState, &shell](const std::string& dialogId, bool open) {
      shell.refreshCommands();
      if (dialogId != logic::kFileManagerDialogId) return;
      shared::ShellLayout layout = shellState.get().layout;
      if (layout.fileManagerOpen == open) return;
      layout.fileManagerOpen = open;
      shellState.updateLayout(layout);
    });
    // 首选项里的“快捷键”页用外壳的快捷键模型；设置快捷键时对话框窗口把按下的键交给它
    dialogs.setBody(logic::kPreferencesDialogId, [&preferencesController, &userDataController, &shell] { return std::make_unique<ui::PreferencesContent>(preferencesController, userDataController, &shell.keybindings()); }, true);
    dialogs.setShortcutCapture(logic::kPreferencesDialogId, [&shell](int virtualKey, unsigned modifiers) { return shell.keybindings().shortcutKeyPressed(virtualKey, modifiers); });
    std::optional<infra::ScreenHostAdapter> screenHost;
    platform::WindowModes* modes = nullptr;
    ui::ShellView* shellView = nullptr;
    ui::ScreenWidget* screenWidget = nullptr;

    // 主窗口：按系统主题创建，读到首选项里的主题后再切换
    entry::ThemeSource themeSource = entry::ThemeSource::System;
    rujian::ui::HostWindow window(rujian::ui::HostWindow::Options{kWindowTitle, rujian::ui::Size{kWindowWidth, kWindowHeight}, resolveTheme(themeSource)});
    mainWindow = static_cast<HWND>(window.nativeHandle());

    auto content = std::make_unique<ui::MainWindowView>(kAppName);
    ui::MainWindowView* view = content.get();
    window.root().setContent(std::move(content));
    // 标题栏左边的应用标志：可执行文件自带的图标
    view->titleBar().setLogo(std::make_unique<ui::AppLogo>(platform::renderAppIcon));
    view->setBorderVisible(customFrame || !platform::FramelessFrame::compositionEnabled());

    platform::FramelessFrame* framePointer = nullptr;
    // 画面按整数倍显示时窗口的大小（逻辑像素）：画面的大小（其中电视画面的每个像素占整数个设备像素）加上标题栏与状态栏的高度
    const auto windowSizeForScreen = [&runtime, &window, view](int multiple) {
      const contracts::ScreenSettings screen = runtime.view().screen;
      const shared::ScreenSize box = shared::nominalScreenSize(screen.aspect, shared::cropLinesFor(screen.showAllLines), multiple);
      const double scale = window.root().scale();
      const double barsHeight = view->frame().titleBar()->measure(rujian::ui::Size{}).height + view->frame().statusBar()->measure(rujian::ui::Size{}).height;
      // 窗口边框盖在最外圈，画面框左右各让出一个边框宽度
      const double border = ui::ScreenWidget::edgeInset(view->visibleBorderWidth(), scale);
      return rujian::ui::Size{box.width / scale + 2 * border, barsHeight + box.height / scale};
    };
    const auto applyBorderColor = [&] {
      if (framePointer == nullptr) return;
      const rujian::ui::Color border = rujian::ui::windowBorderColor(resolveTheme(themeSource));
      framePointer->setBorderColor(static_cast<unsigned>(border.r()) | (static_cast<unsigned>(border.g()) << 8) | (static_cast<unsigned>(border.b()) << 16));
    };
    const auto applyTheme = [&] {
      window.root().setTheme(resolveTheme(themeSource));
      dialogs.setTheme(resolveTheme(themeSource));
      confirmation.setTheme(resolveTheme(themeSource));
      applyBorderColor();
    };

    platform::FramelessCallbacks callbacks;
    callbacks.hitTest = [view](double x, double y) { return toFrameHit(view->hitTestWindow(rujian::ui::Point{x, y})); };
    callbacks.systemButtonState = [view](platform::FrameHit hover, platform::FrameHit pressed) { view->setSystemButtonState(toTitleBarHit(hover), toTitleBarHit(pressed)); };
    callbacks.maximizedChanged = [view](bool maximized) { view->setMaximized(maximized); };
    callbacks.activeChanged = [view, &screenWidget, &window](bool active) {
      view->setWindowActive(active);
      if (screenWidget != nullptr) screenWidget->setWindowActive(active);
      // 失去激活时菜单等弹层跟着关闭
      if (!active) window.root().dismissLayers();
    };
    callbacks.systemThemeChanged = [&] {
      if (themeSource == entry::ThemeSource::System) applyTheme();
    };
    callbacks.compositionChanged = [view, customFrame](bool enabled) { view->setBorderVisible(customFrame || !enabled); };
    // 点标题栏、系统按钮、缩放边框不会作为客户区的鼠标消息到达控件，打开着的菜单要在这里关掉
    callbacks.nonClientPressed = [&window] { window.root().dismissLayers(); };
    platform::FramelessFrame frame(mainWindow, platform::FramelessOptions{kWindowWidth, kWindowHeight, [&window] { return window.root().scale(); }, customFrame, [&windowSizeForScreen] {
                                     const rujian::ui::Size minimum = windowSizeForScreen(1);
                                     return std::make_pair(minimum.width, minimum.height);
                                   }},
                                   std::move(callbacks));
    framePointer = &frame;
    applyBorderColor();
    window.setMessageHook([&](unsigned message, std::uintptr_t wParam, std::intptr_t lParam, std::intptr_t& result) {
      // 主窗口的位置、大小、最小化、置顶变化时，停靠着的对话框（媒体库）跟着动
      if (message == WM_WINDOWPOSCHANGED) dialogs.ownerWindowChanged();
      // 主窗口被激活（含点任务栏按钮）时，停靠着的对话框一起提到最前面
      if (message == WM_ACTIVATE && LOWORD(wParam) != WA_INACTIVE && HIWORD(wParam) == 0) dialogs.ownerActivated();
      if (frame.handle(message, wParam, lParam, result)) return true;
      if (modes != nullptr && modes->handle(message, wParam, lParam, result)) return true;
      if (screenHost && screenHost->handleMessage(message, wParam, lParam, result)) return true;
      if (shellView == nullptr) return false;
      switch (message) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
          // 快捷键与 Alt+助记字母；已处理的按键不再交给控件
          if (shellView->handleKeyDown(static_cast<int>(wParam), currentModifiers(), (lParam & 0x40000000) != 0)) {
            result = 0;
            return true;
          }
          return false;
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN: {
          const double pointScale = window.root().scale();
          shellView->handleMouseDown(rujian::ui::Point{GET_X_LPARAM(lParam) / pointScale, GET_Y_LPARAM(lParam) / pointScale});
          return false;
        }
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
          shellView->handleMouseUp();
          return false;
        default:
          return false;
      }
    });
    frame.attach();

    const double scale = window.root().scale();
    // 启动大小固定是画面 3 倍，菜单的对勾跟着回到 3x
    const rujian::ui::Size startSize = windowSizeForScreen(kStartScreenSize);
    if (shellState.get().layout.screenSize != kStartScreenSize) {
      shared::ShellLayout layout = shellState.get().layout;
      layout.screenSize = kStartScreenSize;
      shellState.updateLayout(layout);
    }
    platform::placeWindow(mainWindow, static_cast<int>(std::lround(startSize.width * scale)), static_cast<int>(std::lround(startSize.height * scale)));

    // 窗口模式（全屏、置顶、拖放）与运行画面宿主
    windowControl.onQuit = [window = mainWindow] { PostMessageW(window, WM_CLOSE, 0, 0); };
    std::optional<platform::WindowModes> windowModes;
    windowModes.emplace(
        mainWindow, frame,
        [&] {
          shell.setWindowState(windowModes->fullScreen(), windowModes->alwaysOnTop());
          if (shellView != nullptr) shellView->setFullScreen(windowModes->fullScreen());
          if (screenWidget != nullptr) screenWidget->setFullScreen(windowModes->fullScreen());
        },
        [&shell](std::vector<std::string> paths) { shell.dropFiles(paths); });
    modes = &*windowModes;
    windowControl.target = modes;
    windowControl.onScreenSize = [&](int multiple) {
      const rujian::ui::Size size = windowSizeForScreen(multiple);
      const double sizeScale = window.root().scale();
      modes->resizeTo(static_cast<int>(std::lround(size.width * sizeScale)), static_cast<int>(std::lround(size.height * sizeScale)));
    };
    // 上次退出时是置顶的，这次启动沿用
    if (shellState.get().layout.alwaysOnTop) modes->toggleAlwaysOnTop();
    try {
      screenHost.emplace(mainWindow, frames, input, ui, [&logger](const std::string& message) { logger.write({std::nullopt, kMainErrorCode, message, nlohmann::json{{"source", "screenHost"}}}); });
    } catch (const std::runtime_error& error) {
      logger.write({std::nullopt, kMainErrorCode, error.what(), nlohmann::json{{"source", "screenHost"}}});
      platform::showErrorMessage("Ember", "无法初始化画面渲染，当前电脑不支持。\n需要支持 Direct3D 11 的显卡与驱动，或系统自带的软件渲染（Windows 7 SP1 起都带有）。");
      core.stop();
      return 1;
    }
    // 键盘独占时带 Ctrl 或 Alt 的已登记快捷键交给外壳，其余按键都是机器的
    screenHost->setOnShellKey([&shell](int virtualKey, unsigned modifiers) {
      const auto shortcut = shell.shortcutFromKey(virtualKey, modifiers);
      return shortcut && shell.runShortcut(*shortcut);
    });

    // 外壳界面：菜单、系统栏、底部面板与通知，显示区是运行画面，面板内容由这里按标识注入
    std::optional<ui::ShellView> shellViewStorage;
    shellViewStorage.emplace(window.root(), *view, shell, [&ui](std::function<void()> task) { ui.post(std::move(task)); });
    shellView = &*shellViewStorage;
    notifier.target = shellView;
    auto screen = std::make_unique<ui::ScreenWidget>(runtime, *screenHost, input);
    screenWidget = screen.get();
    screenWidget->setEdgeBorder(view->visibleBorderWidth());
    view->setOnBorderChanged([view, screenWidget] { screenWidget->setEdgeBorder(view->visibleBorderWidth()); });
    shellView->setScreen(std::move(screen));
    shellView->setPanelContent(logic::kRuntimePanelId, [&runtime] { return std::make_unique<ui::RuntimePanelContent>(runtime); });
    shellView->setPanelContent(logic::kMediaPanelId, [&media, &dialogs] { return std::make_unique<ui::MediaPanelContent>(media, [&dialogs] { dialogs.openDialog(logic::kFileManagerDialogId); }); });
    shellView->setStatusPopupContent(logic::kPrinterStatusItemId, [&media] { return std::make_unique<ui::PrinterPopupContent>(media); });
    shellView->setFocusScreen([screenWidget] { screenWidget->focusScreen(); });
    shell.setWindowState(false, windowModes->alwaysOnTop());
    shell.attachModules();
    shellView->refresh();

    bool shown = false;
    unsigned showTimer = 0;
    const auto showWindow = [&] {
      if (shown) return;
      shown = true;
      if (showTimer != 0) ui.cancelDelayed(showTimer);
      window.show();
      // 上次媒体库是开着的，这次启动同时打开，停靠在主窗口左边，焦点留在主窗口
      if (shellState.get().layout.fileManagerOpen) dialogs.openDialogInBackground(logic::kFileManagerDialogId);
    };
    showTimer = ui.postDelayed(kThemeWaitMilliseconds, [&] {
      showTimer = 0;
      showWindow();
    });

    entry::ThemeSync themeSync(
        core,
        [&](entry::ThemeSource source) {
          themeSource = source;
          applyTheme();
        },
        [&logger](const std::string& message) { logger.write({std::nullopt, kMainErrorCode, message, nlohmann::json{{"source", "themeSync"}}}); }, showWindow);

    core.start();
    // 自动检查更新：核心就绪后读首选项 update.autoCheck，开启时等几秒再检查一次；升级后第一次启动新版本时打开更新记录
    logic::AutoUpdateCheck autoUpdateCheck(
        router, core, updater,
        [&ui](unsigned delay, std::function<void()> task) {
          const unsigned timer = ui.postDelayed(delay, std::move(task));
          return std::function<void()>([&ui, timer] { ui.cancelDelayed(timer); });
        },
        kAutoUpdateDelayMilliseconds);
    autoUpdateCheck.start();
    logic::showReleaseNotesOnce(updater, EMBER_APP_VERSION, shellState, help, logger);
    const auto diagnosticsPath = platform::environmentVariable("EMBER_WIN_DIAGNOSTICS");
    const auto diagnosticsStart = std::chrono::steady_clock::now();
    if (diagnosticsPath) screenHost->enableLatencyRecording();
    // 命令行带卡带路径（--cartridge=路径 或直接写路径，.nes）时，核心就绪后加载这张卡带；就绪之前发的请求排队。已有实例收到后启动进程的通知时也用它打开卡带
    openCartridge = [&core, &recentCartridges, &logger](const std::string& path) {
      entry::loadAndRememberCartridge(core, recentCartridges, path, [&logger](contracts::CoreReply reply) {
        if (!reply.ok) logger.write({std::nullopt, kMainErrorCode, "指定的卡带加载失败：" + reply.error.code, nlohmann::json{{"source", "launchCartridge"}}});
      });
    };
    if (launch.cartridgePath) openCartridge(*launch.cartridgePath);

    rujian::ui::HostWindow::runMessageLoop();
    openCartridge = nullptr;
    // 对话框的内容引用着外壳的快捷键模型，在外壳销毁之前先关掉
    dialogs.closeAll();

    // 开发期诊断：环境变量 EMBER_WIN_DIAGNOSTICS 给出文件路径时，退出时写出帧计数与画面延迟
    if (diagnosticsPath) {
      const auto stats = frames.stats();
      const auto latency = screenHost->latency();
      const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - diagnosticsStart).count();
      const nlohmann::json report{{"seconds", seconds}, {"published", stats.published}, {"consumed", stats.consumed}, {"dropped", stats.dropped}, {"latency", {{"count", latency.count}, {"averageMs", latency.average}, {"p95Ms", latency.p95}, {"maxMs", latency.max}}}};
      std::ofstream(platform::pathFromUtf8(*diagnosticsPath), std::ios::binary | std::ios::trunc) << report.dump(2);
    }
    // 退出：先断开各模块的常驻部分，再保存界面状态、停止核心
    shell.detachModules();
    shellState.flush();
    recentCartridges.flush();
    lastDirectories.flush();
    core.stop();
    mainWindow = nullptr;
  } catch (const std::exception& error) {
    logger.write({std::nullopt, kMainErrorCode, std::string("主窗口出错：") + error.what(), nlohmann::json{{"source", "mainWindow"}}});
    platform::showErrorMessage("Ember", std::string("无法启动：") + error.what());
    core.stop();
    return 1;
  }
  return 0;
}

}  // namespace ember::win32::bootstrap
