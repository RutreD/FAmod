module;
#include <Windows.h>
#include <imgui.h>
#include <rcmp.hpp>
#if defined(_DEBUG)
#include <cstdio>
#endif

export module core.app;

import std;
import core;
import imgui_hook;

import patch.range_rings;
import patch.range_ring_stencil;
import patch.minimap_ranges;
import patch.network_stats;
import patch.health_bars;
import patch.share_factory_assist;
import patch.post_process;
import patch.replay_desync;
import patch.reclaim_zoom;
import patch.assist_construction;
import patch.xact_clock;
import patch.horizontal_plus_camera;
import patch.borderless;
import fa;

namespace {

#if defined(_DEBUG)
void SetupConsole() {
  if (!AllocConsole())
    return;

  FILE *f = nullptr;
  freopen_s(&f, "CONOUT$", "w", stdout);
  freopen_s(&f, "CONOUT$", "w", stderr);
  freopen_s(&f, "CONIN$", "r", stdin);

  std::cout.clear();
  std::clog.clear();
  std::cerr.clear();
  std::cin.clear();

  const HANDLE h_con_out =
      CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE,
                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                  FILE_ATTRIBUTE_NORMAL, nullptr);
  const HANDLE h_con_in =
      CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE,
                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                  FILE_ATTRIBUTE_NORMAL, nullptr);

  SetStdHandle(STD_OUTPUT_HANDLE, h_con_out);
  SetStdHandle(STD_ERROR_HANDLE, h_con_out);
  SetStdHandle(STD_INPUT_HANDLE, h_con_in);

  std::wcout.clear();
  std::wclog.clear();
  std::wcerr.clear();
  std::wcin.clear();

  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);

  // Disable the close button on the console window to prevent accidental
  // shutdown.
  if (HWND hwnd = GetConsoleWindow()) {
    if (HMENU menu = GetSystemMenu(hwnd, FALSE)) {
      DeleteMenu(menu, SC_CLOSE, MF_BYCOMMAND);
    }
  }
}
#endif

} // namespace

export namespace core::app {

void Initialize() {
#if defined(_DEBUG)
  ImGuiHook::OnFrame += [] { ImGui::ShowDemoWindow(); };
#endif

  fa::EngineRuntime::Initialize();
  core::events::Initialize();

  auto &registry = PatchRegistry::Instance();
  registry.RegisterPatch<RangeRingsPatch>();
  registry.RegisterPatch<RangeRingStencilPatch>();
  registry.RegisterPatch<HealthBarsPatch>();
  registry.RegisterPatch<NetworkStatsPatch>();
  registry.RegisterPatch<MinimapRangesPatch>();
  registry.RegisterPatch<ShareFactoryAssistPatch>();
  registry.RegisterPatch<PostProcessPatch>();
  registry.RegisterPatch<ReplayDesyncPatch>();
  registry.RegisterPatch<ReclaimZoomPatch>();
  registry.RegisterPatch<AssistConstructionOrdersPatch>();
  registry.RegisterPatch<XactClockPatch>();
  registry.RegisterPatch<HorizontalPlusCameraPatch>();
  registry.RegisterPatch<BorderlessPatch>();

  registry.LoadAll(GetSettings());
  registry.ApplyAll();

  ImGuiHook::OnInitialize += [&] {
    // Address 0x0096D090 is Forged Alliance's WndProc function
    rcmp::hook_function<0x0096D090,
                        rcmp::stdcall_t<LRESULT(HWND, UINT, WPARAM, LPARAM)>>(
        [](auto original, HWND hWnd, UINT uMsg, WPARAM wParam,
           LPARAM lParam) -> LRESULT {
          if (uMsg == WM_DESTROY) {
            ImGuiHook::D3D9::Uninstall();
            return original(hWnd, uMsg, wParam, lParam);
          }

          auto signal_results =
              ImGuiHook::OnWndProc.emit_iterate(hWnd, uMsg, wParam, lParam);
          if (std::ranges::contains(signal_results, true))
            return 0;

          if (core::ui::IsOpen()) {
            if (ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam))
              return 0;
            auto &io = ImGui::GetIO();
            if (uMsg >= WM_KEYFIRST && uMsg <= WM_KEYLAST) {
              if (io.WantCaptureKeyboard)
                return 0;
            }
            if (uMsg >= WM_MOUSEFIRST && uMsg <= WM_MOUSELAST) {
              if (io.WantCaptureMouse)
                return 0;
            }
          }

          return original(hWnd, uMsg, wParam, lParam);
        });

    core::ui::Initialize();
  };

  ImGuiHook::OnFrame += [] { core::ui::Render(); };
  ImGuiHook::D3D9::Install(ImGuiHook::D3D9::Method::EndScene);
}

void HookWinMain() {
  // Moho WinMain (0x008D44A0). The CRT has finished and every static of the
  // game is constructed by the time it runs, the loader lock is released, and
  // no window / D3D device exists yet.
  rcmp::hook_function<
      0x008D44A0, rcmp::stdcall_t<int(HINSTANCE, HINSTANCE, LPSTR, int)>>(
      [](auto original, HINSTANCE inst, HINSTANCE prev, LPSTR cmd,
         int show) -> int {
#if defined(_DEBUG)
        SetupConsole();
        std::println("FAmod loaded. Press \"~\" in-game to open the patch manager.");
#endif
        Initialize();
        return original(inst, prev, cmd, show);
      });
}

} // namespace core::app
