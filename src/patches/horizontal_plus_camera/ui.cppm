module;
#include <imgui.h>

module patch.horizontal_plus_camera;
import core;

void HorizontalPlusCameraPatch::RenderUi() {
  ImGui::Checkbox(tr("Use Hor+ world camera",
                     {{Language::Russian, "Использовать Hor+ камеру мира"},
                      {Language::Chinese, "启用 Hor+ 世界视角"}}),
                  &enabled_);
  ImGui::SetItemTooltip(
      "%s",
      tr("Uses 4:3 as the reference framing. Widescreen and ultrawide world "
         "views retain the vanilla 4:3 vertical view and reveal additional "
         "world horizontally. Each split-screen viewport is adjusted "
         "independently.",
         {{Language::Russian,
           "Использует 4:3 как эталонный кадр. На широкоформатных и "
           "ультрашироких экранах сохраняется ванильный вертикальный обзор "
           "4:3 и открывается дополнительное пространство по горизонтали. "
           "Каждый экран в режиме разделённого экрана настраивается отдельно."},
          {Language::Chinese,
           "以 4:3 作为基准画面。宽屏与超宽屏世界视图将保留原版 4:3 "
           "垂直视野并横向显示更多区域。分屏模式下的每个视口都会独立调整。"}})
          .c_str());
}
