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

  if (enabled_) {
    ImGui::Indent();
    changed |= ImGui::Checkbox(
        tr("Only during match (disable in lobby)##Borderless",
           {{Language::Russian,
             "Только во время матча (выкл. в лобби)##Borderless"},
            {Language::Chinese, "仅在对局期间（大厅中禁用）##Borderless"}}),
        &in_match_only_);
    ImGui::SetItemTooltip(
        "%s",
        tr("Keeps the game in its normal window while in menus and lobby, "
           "switches to borderless when a match starts, and restores the "
           "window when the match ends.",
           {{Language::Russian,
             "Оставляет игру в обычном окне в меню и лобби, включает режим "
             "без рамки при старте матча и возвращает окно после выхода из "
             "матча."},
            {Language::Chinese,
             "在菜单和大厅中保持正常窗口模式，对局开始时切换为无边框，"
             "对局结束后恢复窗口。"}})
            .c_str());
    ImGui::Unindent();
  }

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

  changed |= ImGui::Checkbox(
      tr("Span across monitors",
         {{Language::Russian, "Растянуть на несколько мониторов"},
          {Language::Chinese, "跨越多个显示器"}}),
      &span_monitors_);
  ImGui::SetItemTooltip(
      "%s",
      tr("Stretches the borderless window across all horizontally aligned "
         "monitors.",
         {{Language::Russian,
           "Растягивает окно без рамки на все мониторы, расположенные "
           "горизонтально."},
          {Language::Chinese, "将无边框窗口拉伸至所有横向排列的显示器。"}})
          .c_str());

  if (span_monitors_ && !in_match_only_) {
    ImGui::Indent();
    changed |= ImGui::Checkbox(
        tr("Only during match##Span",
           {{Language::Russian, "Только во время матча##Span"},
            {Language::Chinese, "仅在对局期间##Span"}}),
        &span_in_match_only_);
    ImGui::SetItemTooltip(
        "%s",
        tr("Keeps the lobby and menus on one monitor, and expands across "
           "monitors when a match starts.",
           {{Language::Russian,
             "Оставляет лобби и меню на одном мониторе, а на два монитора "
             "разворачивает только при старте матча."},
            {Language::Chinese,
             "大厅和菜单保持在单个显示器上，仅在对局开始时扩展到多显示器。"}})
            .c_str());
    ImGui::Unindent();
  }

  changed |= ImGui::Checkbox(
      tr("Lock cursor to game window",
         {{Language::Russian, "Запирать курсор в окне игры"},
          {Language::Chinese, "将光标锁定在游戏窗口内"}}),
      &lock_cursor_);
  ImGui::SetItemTooltip(
      "%s",
      tr("Confines the mouse cursor to the borderless window while the game "
         "is active (useful for edge scrolling on multi-monitor setups).",
         {{Language::Russian,
           "Удерживает курсор мыши внутри окна без рамки, пока игра активна "
           "(удобно для прокрутки краем экрана на нескольких мониторах)."},
          {Language::Chinese,
           "游戏处于活动状态时将鼠标光标限制在无边框窗口内"
           "（方便多显示器环境下使用边缘滚动）。"}})
          .c_str());

  if (changed)
    RequestUpdate();
}
