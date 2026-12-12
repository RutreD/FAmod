#include <Windows.h>

import std;
import core.app;

namespace {

enum class GameFlavor {
  Unknown,
  FAForever,
  Steam,
};

[[nodiscard]] GameFlavor DetectGameFlavor() noexcept {
  const auto *dos =
      reinterpret_cast<const IMAGE_DOS_HEADER *>(GetModuleHandleW(nullptr));
  if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE) {
    return GameFlavor::Unknown;
  }

  const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(
      reinterpret_cast<const std::uint8_t *>(dos) + dos->e_lfanew);
  if (nt->Signature != IMAGE_NT_SIGNATURE) {
    return GameFlavor::Unknown;
  }

  const auto *section = IMAGE_FIRST_SECTION(nt);
  for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
    const std::string_view name{
        reinterpret_cast<const char *>(section->Name),
        strnlen(reinterpret_cast<const char *>(section->Name), 8)};
    if (name == ".exxt") {
      return GameFlavor::FAForever;
    }
    if (name == ".bind") {
      return GameFlavor::Steam;
    }
  }

  if (nt->FileHeader.TimeDateStamp == 0x4E5C092E) {
    return GameFlavor::Steam;
  }

  return GameFlavor::Unknown;
}

// Unsupported binaries are never patched; just tell the user (from a thread,
// never from DllMain itself).
DWORD WINAPI UnsupportedGameThread(LPVOID param) {
  const auto flavor =
      static_cast<GameFlavor>(reinterpret_cast<std::uintptr_t>(param));
  const wchar_t *msg =
      flavor == GameFlavor::Steam
          ? L"Detected Steam version of Supreme Commander: Forged "
            L"Alliance.\n\n"
            L"FAmod is currently only compatible with FAForever (FAF).\n"
            L"Please launch the game through the FAF Client."
          : L"Detected unsupported game binary.\n\n"
            L"FAmod is currently only compatible with FAForever (FAF).\n"
            L"Please launch the game through the FAF Client.";
  MessageBoxW(nullptr, msg, L"FAmod - Unsupported Game Version",
              MB_OK | MB_ICONWARNING);
  return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID /*reserved*/) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(hModule);
    HMODULE h_dummy{nullptr};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN |
                           GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                       reinterpret_cast<LPCWSTR>(hModule), &h_dummy);

    // Under the loader lock: only read PE headers and patch memory here.
    const auto flavor = DetectGameFlavor();
    if (flavor == GameFlavor::FAForever) {
      core::app::HookWinMain();
    } else if (const HANDLE hThread = CreateThread(
                   nullptr, 0, UnsupportedGameThread,
                   reinterpret_cast<LPVOID>(
                       static_cast<std::uintptr_t>(flavor)),
                   0, nullptr)) {
      CloseHandle(hThread);
    }
  }
  return TRUE;
}