module;
#include <Windows.h>

export module patch.borderless;
import std;
import core;
import fa;
import imgui_hook;

export class BorderlessPatch : public IPatch {
public:
  inline static bool enabled_{true};
  inline static bool auto_switch_fullscreen_{false};

  [[nodiscard]] std::string_view Name() const noexcept override {
    return tr("Borderless Window",
              {{Language::Russian, "Окно без рамки"},
               {Language::Chinese, "无边框窗口"}});
  }

  [[nodiscard]] std::string_view Description() const noexcept override {
    return tr(
        "Removes the title bar and borders of the windowed mode and stretches "
        "the game over the monitor, with live toggling.",
        {{Language::Russian,
          "Убирает заголовок и рамку оконного режима и растягивает игру на "
          "весь монитор с переключением на лету."},
         {Language::Chinese,
          "移除窗口模式的标题栏和边框并将游戏拉伸至全屏，支持实时切换。"}});
  }

  void Apply() override;
  void RenderUi() override;
  static void RequestUpdate() noexcept;

  void BindSettings(SettingsBinder &b) override {
    b.Bind("Borderless.enabled", enabled_, true);
    b.Bind("Borderless.autoSwitchFullscreen", auto_switch_fullscreen_, false);
  }
};

namespace {

constexpr LONG kFrameBits = WS_CAPTION | WS_THICKFRAME | WS_SYSMENU |
                            WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_MAXIMIZE;

bool g_applied = false;
bool g_busy = false;
bool g_was_fullscreen = false;
std::string g_fullscreen_arg;
LONG g_our_style = 0;
LONG g_saved_style = 0;
RECT g_saved_rect{};
bool g_saved_maximized = false;

[[nodiscard]] bool EngineReady() noexcept {
  return fa::g_MainWindow.get() != nullptr &&
         fa::g_RenViewport.get() != nullptr && !fa::g_DeviceLock.get();
}

void SyncEngineToWindow() {
  fa::g_DeviceLock = true;
  fa::ApplyClientSize(fa::g_MainWindow.get(), nullptr);
  fa::g_DeviceLock = false;
}

[[nodiscard]] bool IsFullscreen(HWND hwnd, LONG style) noexcept {
  return !g_applied && (style & WS_CAPTION) == 0 && IsWindowVisible(hwnd) &&
         !IsIconic(hwnd);
}

[[nodiscard]] bool NeedsWork(HWND hwnd, LONG style) noexcept {
  if (g_applied && style != g_our_style)
    return true;
  if (!BorderlessPatch::enabled_)
    return g_applied;
  if (g_applied || IsIconic(hwnd))
    return false;
  if ((style & WS_CAPTION) == WS_CAPTION && !(style & WS_POPUP))
    return true;
  return BorderlessPatch::auto_switch_fullscreen_ && IsFullscreen(hwnd, style);
}

void SwitchFullscreenToWindowed(HWND hwnd) {
  RECT client{};
  GetClientRect(hwnd, &client);
  DEVMODEW dm{};
  dm.dmSize = sizeof(dm);
  EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm);
  const DWORD fps = dm.dmDisplayFrequency > 1 ? dm.dmDisplayFrequency : 60;
  g_fullscreen_arg = std::format("{},{},{}", client.right - client.left,
                                 client.bottom - client.top, fps);
  fa::ConExecute("SC_PrimaryAdapter windowed");
  g_was_fullscreen = (GetWindowLongW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION;
}

void EnterBorderless(HWND hwnd) {
  g_saved_maximized = IsZoomed(hwnd) != FALSE;
  WINDOWPLACEMENT wp{sizeof(wp)};
  GetWindowPlacement(hwnd, &wp);
  g_saved_rect = wp.rcNormalPosition;
  if (g_saved_maximized)
    ShowWindow(hwnd, SW_RESTORE);
  g_saved_style = GetWindowLongW(hwnd, GWL_STYLE);

  MONITORINFO mi{sizeof(mi)};
  if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi))
    return;

  fa::g_DeviceLock = true;
  g_our_style = (g_saved_style & ~kFrameBits) | WS_POPUP;
  SetWindowLongW(hwnd, GWL_STYLE, g_our_style);
  SetWindowPos(hwnd, nullptr, mi.rcMonitor.left, mi.rcMonitor.top,
               mi.rcMonitor.right - mi.rcMonitor.left,
               mi.rcMonitor.bottom - mi.rcMonitor.top,
               SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  fa::g_DeviceLock = false;
  g_applied = true;
  SyncEngineToWindow();
}

void LeaveBorderless(HWND hwnd) {
  g_applied = false;
  if (GetWindowLongW(hwnd, GWL_STYLE) != g_our_style)
    return;

  if (g_was_fullscreen) {
    g_was_fullscreen = false;
    const std::string line = "SC_PrimaryAdapter " + g_fullscreen_arg;
    fa::ConExecute(line.c_str());
    return;
  }

  fa::g_DeviceLock = true;
  SetWindowLongW(hwnd, GWL_STYLE, g_saved_style & ~WS_MAXIMIZE);
  SetWindowPos(hwnd, nullptr, g_saved_rect.left, g_saved_rect.top,
               g_saved_rect.right - g_saved_rect.left,
               g_saved_rect.bottom - g_saved_rect.top,
               SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  fa::g_DeviceLock = false;
  SyncEngineToWindow();
  if (g_saved_maximized)
    ShowWindow(hwnd, SW_MAXIMIZE);
}

bool OnWndProc(HWND hwnd, UINT msg, WPARAM, LPARAM) {
  if (msg != WM_NULL && msg != WM_ACTIVATEAPP && msg != WM_SETFOCUS)
    return false;
  if (g_busy || hwnd != ImGuiHook::Input::Window || !EngineReady())
    return false;

  const LONG style = GetWindowLongW(hwnd, GWL_STYLE);
  if (!NeedsWork(hwnd, style))
    return false;

  g_busy = true;
  if (g_applied && style != g_our_style) {
    g_applied = false;
    g_was_fullscreen = false;
  } else if (BorderlessPatch::enabled_) {
    if (IsFullscreen(hwnd, style))
      SwitchFullscreenToWindowed(hwnd);
    if ((GetWindowLongW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
      EnterBorderless(hwnd);
  } else {
    LeaveBorderless(hwnd);
  }
  g_busy = false;
  return false;
}

} // namespace

void BorderlessPatch::RequestUpdate() noexcept {
  HWND hwnd = ImGuiHook::Input::Window;
  if (hwnd && IsWindow(hwnd))
    PostMessageW(hwnd, WM_NULL, 0, 0);
}

void BorderlessPatch::Apply() {
  ImGuiHook::OnInitialize += [] { RequestUpdate(); };
  ImGuiHook::OnWndProc += [](HWND h, UINT m, WPARAM w, LPARAM l) {
    return OnWndProc(h, m, w, l);
  };
}
