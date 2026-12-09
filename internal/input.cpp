#include "internal/internal.h"
#include "core/client.h"
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include <commctrl.h>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace drip::internal {
namespace {
constexpr UINT_PTR subclassId=0x44524950;
LRESULT CALLBACK procedure(HWND window,UINT message,WPARAM key,LPARAM data,UINT_PTR,DWORD_PTR) {
    if(!g_ready) return DefSubclassProc(window,message,key,data);
    const bool wasOpen=client().menuOpen.load();
    if(message==WM_KEYDOWN || message==WM_SYSKEYDOWN || message==WM_KEYUP || message==WM_SYSKEYUP)
        client().handleKey(keys::vkToGlfw(key,data),message==WM_KEYDOWN || message==WM_SYSKEYDOWN);
    if(message==WM_KILLFOCUS) client().clearKeys();
    ImGui_ImplWin32_WndProcHandler(window,message,key,data);
    if(wasOpen || client().menuOpen.load()) switch(message) {
        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP:
        case WM_CHAR: case WM_SYSCHAR: case WM_UNICHAR: case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK:
        case WM_XBUTTONDOWN: case WM_XBUTTONUP: case WM_MOUSEWHEEL: case WM_MOUSEHWHEEL: return 0;
        default: break;
    }
    return DefSubclassProc(window,message,key,data);
}
}
bool installWndProc(HWND window) { return SetWindowSubclass(window,procedure,subclassId,0)!=FALSE; }
void removeWndProc() { if(g_hwnd && IsWindow(g_hwnd)) RemoveWindowSubclass(g_hwnd,procedure,subclassId); }
}
