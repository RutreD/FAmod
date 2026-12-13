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
  inline static bool in_match_only_{false};
  inline static bool auto_switch_fullscreen_{false};
  inline static bool span_monitors_{false};
  inline static bool span_in_match_only_{true};
  inline static bool lock_cursor_{false};

  [[nodiscard]] std::string_view Name() const noexcept override {
    return tr("Borderless Window",
              {{Language::Russian, "Окно без рамки"},
               {Language::Chinese, "无边框窗口"}});
  }

  [[nodiscard]] std::string_view Description() const noexcept override {
    return tr(
        "Removes the title bar and borders of the windowed mode and stretches "
        "the game over the monitor (or across multiple monitors), with live "
        "toggling.",
        {{Language::Russian,
          "Убирает заголовок и рамку оконного режима и растягивает игру на "
          "монитор (или несколько мониторов) с переключением на лету."},
         {Language::Chinese,
          "移除窗口模式的标题栏和边框并将游戏拉伸至全屏（支持跨多显示器），"
          "支持实时切换。"}});
  }

  void Apply() override;
  void RenderUi() override;
  static void RequestUpdate() noexcept;

  void BindSettings(SettingsBinder &b) override {
    b.Bind("Borderless.enabled", enabled_, true);
    b.Bind("Borderless.inMatchOnly", in_match_only_, false);
    b.Bind("Borderless.autoSwitchFullscreen", auto_switch_fullscreen_, false);
    b.Bind("Borderless.spanMonitors", span_monitors_, false);
    b.Bind("Borderless.spanInMatchOnly", span_in_match_only_, true);
    b.Bind("Borderless.lockCursor", lock_cursor_, false);
  }
};

namespace {

constexpr LONG kFrameBits = WS_CAPTION | WS_THICKFRAME | WS_SYSMENU |
                            WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_MAXIMIZE;

bool g_applied = false;
bool g_busy = false;
bool g_was_fullscreen = false;
bool g_cursor_clipped = false;
std::string g_fullscreen_arg;
LONG g_our_style = 0;
LONG g_saved_style = 0;
RECT g_saved_rect{};
RECT g_applied_rect{};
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

[[nodiscard]] bool InMatch() noexcept {
  return fa::g_CWldSession.get() != nullptr;
}

[[nodiscard]] bool ShouldBeActive() noexcept {
  return BorderlessPatch::enabled_ &&
         (!BorderlessPatch::in_match_only_ || InMatch());
}

[[nodiscard]] bool ShouldSpan() noexcept {
  return BorderlessPatch::span_monitors_ &&
         (!BorderlessPatch::span_in_match_only_ || InMatch());
}

struct SpanState {
  RECT base;
  RECT span;
};

BOOL CALLBACK EnumSpanMonitorsProc(HMONITOR, HDC, LPRECT r, LPARAM lp) {
  auto *s = reinterpret_cast<SpanState *>(lp);
  if (r->top < s->base.bottom && r->bottom > s->base.top) {
    s->span.left = std::min(s->span.left, r->left);
    s->span.right = std::max(s->span.right, r->right);
    s->span.top = std::max(s->span.top, r->top);
    s->span.bottom = std::min(s->span.bottom, r->bottom);
  }
  return TRUE;
}

[[nodiscard]] RECT GetTargetRect(HWND hwnd) noexcept {
  MONITORINFO mi{sizeof(mi)};
  if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi))
    return {};
  if (!ShouldSpan())
    return mi.rcMonitor;

  SpanState state{mi.rcMonitor, mi.rcMonitor};
  EnumDisplayMonitors(nullptr, nullptr, &EnumSpanMonitorsProc,
                      reinterpret_cast<LPARAM>(&state));
  return state.span;
}

void UpdateCursorClip(HWND hwnd, bool active) noexcept {
  if (ShouldBeActive() && BorderlessPatch::lock_cursor_ && g_applied &&
      active && !IsIconic(hwnd)) {
    RECT r{};
    GetWindowRect(hwnd, &r);
    ClipCursor(&r);
    g_cursor_clipped = true;
  } else if (g_cursor_clipped) {
    ClipCursor(nullptr);
    g_cursor_clipped = false;
  }
}

[[nodiscard]] bool IsFullscreen(HWND hwnd, LONG style) noexcept {
  return !g_applied && (style & WS_CAPTION) == 0 && IsWindowVisible(hwnd) &&
         !IsIconic(hwnd);
}

[[nodiscard]] bool NeedsWork(HWND hwnd, LONG style) noexcept {
  if (g_applied) {
    if (!ShouldBeActive() || style != g_our_style)
      return true;
    const RECT target = GetTargetRect(hwnd);
    return !EqualRect(&g_applied_rect, &target);
  }
  if (!ShouldBeActive() || IsIconic(hwnd))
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
  g_was_fullscreen =
      (GetWindowLongW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION;
}

void ApplyTargetRect(HWND hwnd, const RECT &target) {
  fa::g_DeviceLock = true;
  SetWindowPos(hwnd, nullptr, target.left, target.top,
               target.right - target.left, target.bottom - target.top,
               SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  fa::g_DeviceLock = false;
  g_applied_rect = target;
  SyncEngineToWindow();
}

void EnterBorderless(HWND hwnd) {
  const RECT target = GetTargetRect(hwnd);
  if (IsRectEmpty(&target))
    return;

  g_saved_maximized = IsZoomed(hwnd) != FALSE;
  WINDOWPLACEMENT wp{sizeof(wp)};
  GetWindowPlacement(hwnd, &wp);
  g_saved_rect = wp.rcNormalPosition;
  if (g_saved_maximized)
    ShowWindow(hwnd, SW_RESTORE);
  g_saved_style = GetWindowLongW(hwnd, GWL_STYLE);

  fa::g_DeviceLock = true;
  g_our_style = (g_saved_style & ~kFrameBits) | WS_POPUP;
  SetWindowLongW(hwnd, GWL_STYLE, g_our_style);
  fa::g_DeviceLock = false;
  g_applied = true;
  ApplyTargetRect(hwnd, target);
}

void LeaveBorderless(HWND hwnd) {
  g_applied = false;
  g_applied_rect = {};
  UpdateCursorClip(hwnd, false);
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

bool OnWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM) {
  if (msg != WM_NULL && msg != WM_ACTIVATEAPP && msg != WM_SETFOCUS)
    return false;
  if (g_busy || hwnd != ImGuiHook::Input::Window || !EngineReady())
    return false;

  if (msg == WM_ACTIVATEAPP) {
    UpdateCursorClip(hwnd, wp != FALSE);
  } else if (msg == WM_SETFOCUS) {
    UpdateCursorClip(hwnd, true);
  }

  const LONG style = GetWindowLongW(hwnd, GWL_STYLE);
  if (!NeedsWork(hwnd, style)) {
    if (msg == WM_NULL)
      UpdateCursorClip(hwnd, GetForegroundWindow() == hwnd);
    return false;
  }

  g_busy = true;
  if (g_applied && style != g_our_style) {
    g_applied = false;
    g_was_fullscreen = false;
    g_applied_rect = {};
    UpdateCursorClip(hwnd, false);
  } else if (ShouldBeActive()) {
    if (!g_applied) {
      if (IsFullscreen(hwnd, style))
        SwitchFullscreenToWindowed(hwnd);
      if ((GetWindowLongW(hwnd, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
        EnterBorderless(hwnd);
    } else {
      ApplyTargetRect(hwnd, GetTargetRect(hwnd));
    }
    UpdateCursorClip(hwnd, GetForegroundWindow() == hwnd);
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
  core::events::OnInitWldSession += [](auto *) {
    if (enabled_ && (in_match_only_ || (span_monitors_ && span_in_match_only_)))
      RequestUpdate();
  };
  core::events::OnDestroyWldSession += [] {
    if (enabled_ && (in_match_only_ || (span_monitors_ && span_in_match_only_)))
      RequestUpdate();
  };
}
