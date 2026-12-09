// See ui.h. Everything is drawn by hand on the background draw list: dark
// glass, purple accent gradient, rounded cards, glow + sweep animations.
#include "loader/ui.h"
#include "core/theme.h"
#include "core/theme_ui.h"
#include "core/util.h"
#include "core/branding.h"
#include "overlay/overlay.h" // findGameWindows (process picker)

#include "imgui.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace rain::loader {

UiState g_ui;

static ImFont* s_fMain = nullptr;
static ImFont* s_fBold = nullptr;
static ImFont* s_fSmall = nullptr;

void uiInitFonts() {
  theme::Fonts f = theme::applyImGui();
  s_fMain = f.main;
  s_fBold = f.bold;
  s_fSmall = f.small;
}

static ImU32 imc(uint32_t argb) {
  return IM_COL32((int)(theme::r(argb) * 255.f), (int)(theme::g(argb) * 255.f),
                 (int)(theme::b(argb) * 255.f), (int)(theme::a(argb) * 255.f));
}

void uiRender() {
  ImGuiIO& io = ImGui::GetIO();
  auto [statusLine, detailLine] = g_ui.statusText();

  ImDrawList* dl = ImGui::GetBackgroundDrawList();
  const ImVec2 ws = io.DisplaySize;
  const float t = (float)ImGui::GetTime();
  dl->PushClipRect({ 0, 0 }, ws, true);

  // Host the interactive widgets (card / inject InvisibleButtons) in a fullscreen,
  // chromeless, transparent window -- otherwise ImGui drops them into its default
  // "Debug" window, whose title bar then sits on top of the loader.
  ImGui::SetNextWindowPos({ 0, 0 });
  ImGui::SetNextWindowSize(ws);
  ImGui::Begin("##loader", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
               ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
               ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus);

  // ---- backdrop: deep base + two slowly drifting accent orbs
  dl->AddRectFilled({ 0, 0 }, ws, imc(theme::BG0), 0.f);
  float ox = ws.x * (0.5f + 0.28f * sinf(t * 0.21f));
  float oy = ws.y * (0.30f + 0.10f * cosf(t * 0.17f));
  dl->AddCircleFilled({ ox, oy }, ws.x * 0.55f, imc(0x149510AC), 48);
  dl->AddCircleFilled({ ox, oy }, ws.x * 0.34f, imc(0x12C131DA), 48);
  float ox2 = ws.x * (0.5f - 0.30f * sinf(t * 0.13f + 2.f));
  float oy2 = ws.y * (0.88f + 0.06f * sinf(t * 0.19f));
  dl->AddCircleFilled({ ox2, oy2 }, ws.x * 0.42f, imc(0x0EC131DA), 48);
  dl->AddRectFilled({ 0, 0 }, ws, imc(0x66111111), 0.f); // veil so the orbs stay soft

  const float pad = 30.f;
  const Phase ph = g_ui.phase.load();

  // ===================== loading screen (Working / Success) =====================
  if (ph == Phase::Working || ph == Phase::Success) {
    float cx = ws.x * 0.5f, cy = ws.y * 0.42f;
    const char* word = branding::Name;
    const float lsz = 46.f;
    float tw = 0.f;
    for (int i = 0; word[i]; i++) { char one[2] = { word[i], 0 }; tw += s_fBold->CalcTextSizeA(lsz, FLT_MAX, 0.f, one).x; }
    { float x = cx - tw * 0.5f, y = cy - lsz * 0.6f;
      for (int i = 0; word[i]; i++) { char one[2] = { word[i], 0 };
        dl->AddText(s_fBold, lsz, { x, y }, imc(theme::accentMix(i / 3.f)), one);
        x += s_fBold->CalcTextSizeA(lsz, FLT_MAX, 0.f, one).x; } }
    const char* tag = ph == Phase::Success ? "ready" : "injecting into the game";
    float tgw = s_fSmall->CalcTextSizeA(14.f, FLT_MAX, 0.f, tag).x;
    dl->AddText(s_fSmall, 14.f, { cx - tgw * 0.5f, cy - lsz * 0.6f + lsz + 12.f }, imc(theme::TEXT_DIM), tag);
    // progress bar: eases toward 90% while working, snaps to full on success
    float barW = ws.x * 0.52f, barH = 7.f;
    float bx = cx - barW * 0.5f, byy = cy + 66.f;
    dl->AddRectFilled({ bx, byy }, { bx + barW, byy + barH }, imc(0x24FFFFFF), barH * 0.5f);
    uint64_t sms = g_ui.workStartMs.load();
    float el = sms ? (float)(nowMs() - sms) : 0.f;
    float prog = ph == Phase::Success ? 1.f : std::min(0.9f, el / 1100.f);
    float fillW = std::max(barH, barW * prog);
    dl->AddRectFilled({ bx, byy }, { bx + fillW, byy + barH }, imc(theme::accentMix(0.55f)), barH * 0.5f);
    dl->AddRectFilled({ bx + fillW - 12.f, byy - 2.f }, { bx + fillW + 2.f, byy + barH + 2.f }, imc(0x50C131DA), barH);
    if (!statusLine.empty()) {
      int dots = ph == Phase::Working ? (int)(t * 2.f) % 4 : 0;
      char sbuf[256]; snprintf(sbuf, sizeof(sbuf), "%s%.*s", statusLine.c_str(), dots, "...");
      float sw = s_fSmall->CalcTextSizeA(13.f, FLT_MAX, 0.f, sbuf).x;
      dl->AddText(s_fSmall, 13.f, { cx - sw * 0.5f, byy + 22.f }, imc(0x909A96A0), sbuf);
    }
    if (ph == Phase::Success && nowMs() - g_ui.successAtMs > 1400) g_ui.requestQuit = true;
  } else {
  // ---- title with a per-letter accent gradient
  {
    const char* word = branding::Name;
    float x = pad, y = pad + 4.f;
    for (int i = 0; word[i]; i++) {
      char one[2] = { word[i], 0 };
      dl->AddText(s_fBold, 34.f, { x, y }, imc(theme::accentMix(i / 3.f)), one);
      x += s_fBold->CalcTextSizeA(34.f, FLT_MAX, 0.f, one).x;
    }
    dl->AddText(s_fSmall, 14.f, { pad, y + 42.f }, imc(theme::TEXT_DIM),
               "utility client  ·  minecraft 1.21.11  ·  single player");
  }

  // ---- the supported Internal mode
  const ImVec2 cardTop{pad,pad+92.f},cardBottom{ws.x-pad,pad+184.f};
  {
    dl->AddRectFilled(cardTop,cardBottom,imc(theme::BG2),14.f);
    dl->AddRectFilledMultiColor(cardTop,{cardTop.x+4.f,cardBottom.y},imc(theme::ACCENT_A),imc(theme::ACCENT_B),imc(theme::ACCENT_B),imc(theme::ACCENT_A));
    dl->AddRect(cardTop,cardBottom,imc(0x78C131DA),14.f,0,1.4f);
    dl->AddRectFilled(cardTop,cardBottom,imc(0x149510AC),14.f);
    dl->AddText(s_fBold,17.f,{cardTop.x+16.f,cardTop.y+14.f},imc(theme::TEXT),"Internal");
    dl->AddText(s_fSmall,13.5f,{cardTop.x+16.f,cardTop.y+38.f},imc(0xC89A96A0),"in-game menu and gameplay modules");
    dl->AddText(s_fSmall,13.5f,{cardTop.x+16.f,cardTop.y+55.f},imc(0xC89A96A0),"menu key: Right Shift");
  }

  // ---- target: pick which running Minecraft to use (multiple can be open)
  static std::vector<overlay::GameInstance> s_games;
  static uint64_t s_lastScan = 0;
  if (nowMs() - s_lastScan > 600) { s_games = overlay::findGameWindows(); s_lastScan = nowMs(); }
  DWORD sel = g_ui.targetPid.load();
  bool selOk = false;
  for (auto& gi : s_games) if (gi.pid == sel) selOk = true;
  if (!selOk) { sel = s_games.empty() ? 0 : s_games.front().pid; g_ui.targetPid = sel; }

  float pyy = cardBottom.y + 16.f;
  dl->AddText(s_fSmall, 12.5f, { pad, pyy }, imc(theme::TEXT_DIM),
             s_games.empty() ? "TARGET  ·  start minecraft, then pick it here" : "TARGET");
  pyy += 20.f;
  const float rowH = 36.f, rgap = 6.f;
  int shown = (int)std::min<size_t>(s_games.size(), 3);
  for (int i = 0; i < shown; i++) {
    overlay::GameInstance& gi = s_games[i];
    ImVec2 rtl = { pad, pyy + i * (rowH + rgap) }, rbr = { ws.x - pad, pyy + i * (rowH + rgap) + rowH };
    bool seld = gi.pid == sel;
    bool hov = (g_ui.phase == Phase::Idle || g_ui.phase == Phase::Failed) && ImGui::IsMouseHoveringRect(rtl, rbr);
    ImGui::SetCursorScreenPos(rtl);
    ImGui::PushID(2000 + i);
    if ((g_ui.phase == Phase::Idle || g_ui.phase == Phase::Failed) && ImGui::InvisibleButton("mc", { rbr.x - rtl.x, rbr.y - rtl.y }))
      g_ui.targetPid = gi.pid;
    ImGui::PopID();
    dl->AddRectFilled(rtl, rbr, imc(seld ? 0x2AC131DA : (hov ? 0xFF26262D : theme::BG2)), 10.f);
    dl->AddRect(rtl, rbr, imc(seld ? 0x90C131DA : 0x24FFFFFF), 10.f, 0, seld ? 1.4f : 1.f);
    char title8[160]; title8[0] = 0;
    WideCharToMultiByte(CP_UTF8, 0, gi.title.c_str(), -1, title8, sizeof(title8), nullptr, nullptr);
    dl->AddText(s_fMain, 14.f, { rtl.x + 13.f, rtl.y + 9.f }, imc(seld ? theme::TEXT : theme::TEXT_DIM), title8);
    char pidb[32]; snprintf(pidb, sizeof(pidb), "PID %lu", (unsigned long)gi.pid);
    float pw = s_fSmall->CalcTextSizeA(12.5f, FLT_MAX, 0.f, pidb).x;
    dl->AddText(s_fSmall, 12.5f, { rbr.x - 13.f - pw, rtl.y + 11.f }, imc(0x809A96A0), pidb);
  }
  float pickerBottom = pyy + (shown > 0 ? shown : 1) * (rowH + rgap);

  // ---- inject button (armed only with a chosen target)
  float by = pickerBottom + 12.f;
  float bh = 60.f;
  ImVec2 btl = { pad, by }, bbr = { ws.x - pad, by + bh };
  bool armed = (g_ui.phase == Phase::Idle || g_ui.phase == Phase::Failed) && g_ui.targetPid.load() != 0;
  bool hovB = armed && ImGui::IsMouseHoveringRect(btl, bbr);
  bool clicked = false;
  if (armed) {
    ImGui::SetCursorScreenPos(btl);
    clicked = ImGui::InvisibleButton("inject", { bbr.x - btl.x, bbr.y - btl.y });
  }

  {
    // breathing glow behind the button
    float pulse = 0.5f + 0.5f * sinf(t * 2.2f);
    uint32_t glow = armed ? (uint32_t)(0x2E * (0.45f + 0.55f * pulse)) : g_ui.phase == Phase::Success ? 0x30 : 0x18;
    if (g_ui.phase == Phase::Failed) glow = 0x24;
    dl->AddRectFilled({ btl.x - 6.f, btl.y - 6.f }, { bbr.x + 6.f, bbr.y + 6.f },
                     imc(0x00000000 | (glow << 24) | 0x9510AC), 20.f);
    dl->AddRectFilled({ btl.x - 3.f, btl.y - 3.f }, { bbr.x + 3.f, bbr.y + 3.f },
                     imc(0x0000000 | ((glow / 2) << 24) | 0xC131DA), 18.f);

    uint32_t cA = theme::ACCENT_A, cB = theme::ACCENT_B;
    if (g_ui.phase == Phase::Success) { cA = 0xFF3E9E63; cB = 0xFF55E07F; }
    if (g_ui.phase == Phase::Failed) { cA = 0xFF8C3A3A; cB = 0xFFFF5C5C; }
    if (hovB) { cA = theme::accentMix(0.25f); cB = theme::accentMix(0.85f); }

    dl->AddRectFilledMultiColor(btl, bbr, imc(cA), imc(cB), imc(cB), imc(cA));

    // moving sheen while working
    if (g_ui.phase == Phase::Working) {
      float w = bbr.x - btl.x;
      float band = 90.f;
      float x = btl.x - band + fmodf(t * 420.f, w + band * 2.f);
      dl->PushClipRect(btl, bbr, true);
      dl->AddRectFilledMultiColor({ x, btl.y }, { x + band, bbr.y },
                                  imc(0x00FFFFFF), imc(0x38FFFFFF), imc(0x38FFFFFF), imc(0x00FFFFFF));
      dl->PopClipRect();
    }

    // label
    const char* label = "INJECT";
    if (g_ui.phase == Phase::Working) label = "INJECTING";
    else if (g_ui.phase == Phase::Success) label = "INJECTED";
    else if (g_ui.phase == Phase::Failed) label = "FAILED";
    ImVec2 ts = s_fBold->CalcTextSizeA(21.f, FLT_MAX, 0.f, label);
    dl->AddText(s_fBold, 21.f, { (btl.x + bbr.x - ts.x) * 0.5f, btl.y + (bh - ts.y) * 0.5f },
               imc(0xFFFFFFFF), label);

    // success check-mark, drawn on
    if (g_ui.phase == Phase::Success) {
      float k = std::min(1.f, (nowMs() - g_ui.successAtMs) / 380.f);
      ImVec2 c = { (btl.x + bbr.x) * 0.5f, btl.y + bh * 0.5f };
      ImVec2 p1 = { c.x - 34.f, c.y + 2.f }, p2 = { c.x - 10.f, c.y + 24.f }, p3 = { c.x + 38.f, c.y - 26.f };
      dl->AddLine(p1, { p1.x + (p2.x - p1.x) * std::min(1.f, k * 2.f), p1.y + (p2.y - p1.y) * std::min(1.f, k * 2.f) },
                 imc(0xFFFFFFFF), 4.5f);
      if (k > 0.5f) {
        float k2 = (k - 0.5f) * 2.f;
        dl->AddLine(p2, { p2.x + (p3.x - p2.x) * k2, p2.y + (p3.y - p2.y) * k2 }, imc(0xFFFFFFFF), 4.5f);
      }
    }
  }
  if (clicked) { g_ui.workStartMs = nowMs(); g_ui.phase = Phase::Working; } // main picks this up

  // ---- status line
  {
    const char* txt = nullptr;
    if (g_ui.phase == Phase::Idle) txt = "select Minecraft, then inject";
    else if (g_ui.phase == Phase::Working) txt = statusLine.c_str();
    else if (g_ui.phase == Phase::Failed) txt = statusLine.c_str();
    if (txt && *txt) {
      int dots = g_ui.phase == Phase::Working ? (int)(t * 2.f) % 4 : 0;
      char buf[256];
      snprintf(buf, sizeof(buf), "%s%.*s", txt, dots, "...");
      dl->AddText(s_fMain, 15.f, { pad, by + bh + 14.f },
                 imc(g_ui.phase == Phase::Failed ? theme::RED : theme::TEXT_DIM), buf);
    }
    if (!detailLine.empty() && g_ui.phase != Phase::Idle)
      dl->AddText(s_fSmall, 13.f, { pad, by + bh + 36.f }, imc(0xB09A96A0), detailLine.c_str());
  }
  } // end else (picker screen: idle / failed)

  // ---- footer
  dl->AddText(s_fSmall, 12.5f, { pad, ws.y - 26.f }, imc(0x609A96A0),
              "3 modules  ·  local session");

  // success fade -> quit
  if (g_ui.phase == Phase::Success && nowMs() - g_ui.successAtMs > 2300) g_ui.requestQuit = true;

  ImGui::End();
  dl->PopClipRect();
}

} // namespace rain::loader
