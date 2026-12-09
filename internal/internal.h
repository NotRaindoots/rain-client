#pragma once
#include "core/util.h"
namespace rain::internal {
extern bool g_ready;
extern HWND g_hwnd;
bool installWndProc(HWND hwnd);
void removeWndProc();
bool startUi();
int renderUi();
void stopUi();
namespace menu {
void applyTheme();
void render();
float backdropAlpha();
}
}
