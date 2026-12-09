// RAIN loader: Internal attachment + a single animated Inject button.
// Drawn by the UI thread; the worker thread (main.cpp) reports progress via
// setStatus/phase. Everything UI-visible is safe to touch from either thread.
#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>

namespace rain::loader {

enum class Phase { Idle, Working, Success, Failed };

struct UiState {
  std::atomic<Phase> phase{Phase::Idle};
  std::atomic<bool> requestQuit{false};   // set by the UI after the success fade
  std::atomic<uint64_t> successAtMs{0};  // for the check-mark + fade timing
  std::atomic<uint64_t> workStartMs{0};  // when INJECT was pressed (loading bar)
  std::atomic<unsigned long> targetPid{0}; // Minecraft process the user picked (0 = auto)

  // status strings: written by the worker, read by the UI
  void setStatus(const std::string& s, const std::string& d = "") {
    std::lock_guard<std::mutex> lk(mtx);
    status = s;
    detail = d;
  }
  std::pair<std::string, std::string> statusText() const {
    std::lock_guard<std::mutex> lk(mtx);
    return { status, detail };
  }

private:
  mutable std::mutex mtx;
  std::string status, detail;
};

extern UiState g_ui;

// Load fonts + style (call once, right after ImGui::CreateContext and BEFORE
// the backend Init so the atlas builds with the fonts in place).
void uiInitFonts();

// Between ImGui::NewFrame() and ImGui::Render().
void uiRender();

} // namespace rain::loader
