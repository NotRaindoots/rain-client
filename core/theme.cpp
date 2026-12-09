// Shared ImGui theme (see theme_ui.h).
#include "core/theme_ui.h"
#include "core/theme.h"
#include <filesystem>

namespace drip::theme {

static ImVec4 cv(uint32_t argb) {
  return ImVec4(theme::r(argb), theme::g(argb), theme::b(argb), theme::a(argb));
}

Fonts applyImGui() {
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr; // UI preferences and panel positions use their own files.
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.MouseDrawCursor = false;

  auto loadFont = [](const char* const* paths, int n, float size) -> ImFont* {
    for (int i = 0; i < n; i++) {
      if (!std::filesystem::is_regular_file(paths[i])) continue;
      ImFont* f = ImGui::GetIO().Fonts->AddFontFromFileTTF(paths[i], size);
      if (f) return f;
    }
    return nullptr;
  };
  const char* mainPaths[] = { "C:\\Windows\\Fonts\\SegoeUIVariable.ttf", "C:\\Windows\\Fonts\\segoeuisl.ttf", "C:\\Windows\\Fonts\\segoeui.ttf" };
  const char* boldPaths[] = { "C:\\Windows\\Fonts\\SegoeUIVariableDisplay.ttf", "C:\\Windows\\Fonts\\segoeuib.ttf", "C:\\Windows\\Fonts\\segoeui.ttf" };
  Fonts f;
  f.main = loadFont(mainPaths, 3, 17.f);
  f.bold = loadFont(boldPaths, 3, 18.f);
  f.small = loadFont(mainPaths, 3, 14.f);
  if (!f.main) f.main = ImGui::GetIO().Fonts->AddFontDefault();
  if (!f.bold) f.bold = f.main;
  if (!f.small) f.small = f.main;

  ImGuiStyle& st = ImGui::GetStyle();
  st.WindowRounding = 18.f; st.ChildRounding = 14.f; st.FrameRounding = 10.f;
  st.PopupRounding = 12.f; st.GrabRounding = 8.f; st.ScrollbarRounding = 10.f;
  st.WindowBorderSize = 0.f; st.ChildBorderSize = 0.f; st.FrameBorderSize = 0.f; st.PopupBorderSize = 0.f;
  st.WindowPadding = { 20.f, 18.f }; st.FramePadding = { 12.f, 8.f };
  st.ItemSpacing = { 10.f, 10.f }; st.ItemInnerSpacing = { 10.f, 6.f };
  st.ScrollbarSize = 12.f; st.GrabMinSize = 10.f;

  st.Colors[ImGuiCol_Text] = cv(theme::TEXT);
  st.Colors[ImGuiCol_TextDisabled] = cv(theme::TEXT_DIM);
  st.Colors[ImGuiCol_WindowBg] = cv(0xF21B1B1E);
  st.Colors[ImGuiCol_PopupBg] = cv(0xF21B1B1E);
  st.Colors[ImGuiCol_Border] = cv(0x50C131DA);
  st.Colors[ImGuiCol_FrameBg] = cv(0xFF232323);
  st.Colors[ImGuiCol_FrameBgHovered] = cv(0xFF2C2C33);
  st.Colors[ImGuiCol_FrameBgActive] = cv(0xFF32323B);
  st.Colors[ImGuiCol_TitleBg] = cv(0xFF1B1B1E);
  st.Colors[ImGuiCol_TitleBgActive] = cv(0xFF1B1B1E);
  st.Colors[ImGuiCol_Button] = cv(0xFF232323);
  st.Colors[ImGuiCol_ButtonHovered] = cv(0xFF2A2A33);
  st.Colors[ImGuiCol_ButtonActive] = cv(0xFF9510AC);
  st.Colors[ImGuiCol_Header] = cv(0x00FFFFFF);
  st.Colors[ImGuiCol_HeaderHovered] = cv(0x22C131DA);
  st.Colors[ImGuiCol_HeaderActive] = cv(0x3AC131DA);
  st.Colors[ImGuiCol_SliderGrab] = cv(theme::ACCENT);
  st.Colors[ImGuiCol_SliderGrabActive] = cv(theme::ACCENT_B);
  st.Colors[ImGuiCol_CheckMark] = cv(theme::ACCENT);
  st.Colors[ImGuiCol_ScrollbarBg] = cv(0x00111111);
  st.Colors[ImGuiCol_ScrollbarGrab] = cv(0x55555555);
  st.Colors[ImGuiCol_ScrollbarGrabHovered] = cv(0x88888888);
  st.Colors[ImGuiCol_ScrollbarGrabActive] = cv(theme::ACCENT);
  st.Colors[ImGuiCol_ResizeGrip] = cv(0x00000000);
  st.Colors[ImGuiCol_Tab] = cv(0xFF232323);
  st.Colors[ImGuiCol_TabHovered] = cv(0xFF2A2A33);
  st.Colors[ImGuiCol_TabActive] = cv(0xFF9510AC);
  return f;
}

} // namespace drip::theme
