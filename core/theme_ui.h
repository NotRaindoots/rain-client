// ImGui look & feel shared by the in-game menu and the loader: dark glass,
// purple accent, rounded everything. Pure presentation -- no client state.
#pragma once
#include "imgui.h"

namespace drip::theme {

struct Fonts {
  ImFont* main = nullptr;
  ImFont* bold = nullptr;
  ImFont* small = nullptr;
};

// Applies style + colors and loads Segoe UI Variable from C:\Windows\Fonts
// (falls back to segoeui / the default font). Call once after CreateContext.
Fonts applyImGui();

} // namespace drip::theme
