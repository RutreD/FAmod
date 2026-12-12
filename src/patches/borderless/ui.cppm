module;
#include <imgui.h>

module patch.borderless;
import core;

void BorderlessPatch::RenderUi() {
  bool changed = false;
  changed |= ImGui::Checkbox(
      tr("Borderless windowed mode",
         {{Language::Russian, "Оконный режим без рамки"},
          {Language::Chinese, "无边框窗口模式"}}),
      &enabled_);
  ImGui::SetItemTooltip(
      "%s",
      tr("Toggles borderless fullscreen in Windowed mode and restores the "
         "original window when turned off.",
         {{Language::Russian,
           "Переключает оконный режим в полноэкранный без рамки и возвращает "
           "исходное окно при отключении."},
          {Language::Chinese,
           "在窗口模式下切换无边框全屏，并在关闭时恢复原窗口。"}})
          .c_str());

  changed |= ImGui::Checkbox(
      tr("Switch Fullscreen to Windowed automatically",
         {{Language::Russian, "Переключать из полноэкранного режима"},
          {Language::Chinese, "自动将全屏切换为窗口模式"}}),
      &auto_switch_fullscreen_);
  ImGui::SetItemTooltip(
      "%s",
      tr("If the game is in Fullscreen mode, switches it to Windowed when "
         "Borderless is enabled and restores Fullscreen when disabled.",
         {{Language::Russian,
           "Если игра в полноэкранном режиме, переключает её в оконный при "
           "включении патча и возвращает полноэкранный при отключении."},
          {Language::Chinese,
           "若游戏处于全屏模式，启用无边框时自动切换为窗口模式，"
           "禁用时恢复全屏。"}})
          .c_str());

  if (changed)
    RequestUpdate();
}
