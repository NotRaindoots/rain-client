#include "overlay/overlay.h"
#include "core/client.h"
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include <dwmapi.h>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace rain::overlay {
State g_state;
namespace {
LRESULT CALLBACK procedure(HWND window,UINT message,WPARAM key,LPARAM data) {
    if(ImGui::GetCurrentContext()) {
        if(message==WM_KEYDOWN || message==WM_SYSKEYDOWN || message==WM_KEYUP || message==WM_SYSKEYUP)
            client().handleKey(keys::vkToGlfw(key,data),message==WM_KEYDOWN || message==WM_SYSKEYDOWN);
        if(message==WM_KILLFOCUS)client().clearKeys();
        if(ImGui_ImplWin32_WndProcHandler(window,message,key,data)) return 1;
    }
    switch(message) {
        case WM_SIZE: if(key!=SIZE_MINIMIZED){g_state.width=LOWORD(data);g_state.height=HIWORD(data);} return 0;
        case WM_CLOSE: g_state.closing=true;return 0;
        case WM_DESTROY: PostQuitMessage(0);return 0;
        default:return DefWindowProcW(window,message,key,data);
    }
}
}
std::vector<GameInstance> findGameWindows() {
    std::vector<GameInstance> result;
    EnumWindows([](HWND window,LPARAM pointer)->BOOL {
        if(!IsWindowVisible(window))return TRUE;
        wchar_t title[2048]{},type[128]{};GetWindowTextW(window,title,2048);GetClassNameW(window,type,128);
        std::wstring name=title,kind=type;
        for(auto& c:name)c=static_cast<wchar_t>(towlower(c));for(auto& c:kind)c=static_cast<wchar_t>(towlower(c));
        if(name.find(L"minecraft")==std::wstring::npos && kind.find(L"glfw")==std::wstring::npos)return TRUE;
        DWORD pid=0;GetWindowThreadProcessId(window,&pid);
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!process)return TRUE;
        wchar_t image[32768]{};DWORD size=32768;bool java=false;
        if(QueryFullProcessImageNameW(process,0,image,&size)){auto executable=fs::path(image).filename().wstring();for(auto& c:executable)c=static_cast<wchar_t>(towlower(c));java=executable==L"java.exe" || executable==L"javaw.exe";}
        CloseHandle(process);if(!java)return TRUE;
        auto& games=*reinterpret_cast<std::vector<GameInstance>*>(pointer);
        if(std::none_of(games.begin(),games.end(),[&](const auto& game){return game.pid==pid;}))games.push_back({window,pid,title});
        return TRUE;
    },reinterpret_cast<LPARAM>(&result));
    return result;
}
HWND findGameWindowPid(DWORD pid,DWORD* found){for(const auto& game:findGameWindows())if(!pid || game.pid==pid){if(found)*found=game.pid;return game.hwnd;}return nullptr;}
bool createOverlayWindow(const wchar_t* title,const wchar_t* className) {
    WNDCLASSEXW type{};type.cbSize=sizeof(type);type.hInstance=GetModuleHandleW(nullptr);type.lpfnWndProc=procedure;type.lpszClassName=className;type.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassExW(&type) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    const bool overlay=g_state.mode==Mode::Overlay;
    DWORD style=overlay?WS_POPUP:WS_OVERLAPPEDWINDOW;
    DWORD extended=overlay?WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOREDIRECTIONBITMAP:0;
    RECT area{0,0,g_state.width,g_state.height};AdjustWindowRectEx(&area,style,FALSE,extended);
    g_state.hwnd=CreateWindowExW(extended,className,title,style,CW_USEDEFAULT,CW_USEDEFAULT,area.right-area.left,area.bottom-area.top,nullptr,nullptr,type.hInstance,nullptr);
    if(!g_state.hwnd)return false;
    BOOL dark=TRUE;DwmSetWindowAttribute(g_state.hwnd,20,&dark,sizeof(dark));
    RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    SetWindowPos(g_state.hwnd,nullptr,work.left+(work.right-work.left-(area.right-area.left))/2,work.top+(work.bottom-work.top-(area.bottom-area.top))/2,0,0,SWP_NOSIZE|SWP_NOZORDER);
    ShowWindow(g_state.hwnd,SW_SHOW);UpdateWindow(g_state.hwnd);return true;
}
void setClickThrough(bool on){auto style=GetWindowLongPtrW(g_state.hwnd,GWL_EXSTYLE);SetWindowLongPtrW(g_state.hwnd,GWL_EXSTYLE,on?style|WS_EX_TRANSPARENT:style&~WS_EX_TRANSPARENT);}
void trackGameWindow(){if(!g_state.gameHwnd)return;RECT area{};if(!GetClientRect(g_state.gameHwnd,&area))return;POINT at{0,0};ClientToScreen(g_state.gameHwnd,&at);SetWindowPos(g_state.hwnd,HWND_TOPMOST,at.x,at.y,area.right,area.bottom,SWP_NOACTIVATE);g_state.gameFocused=GetForegroundWindow()==g_state.gameHwnd;}
void dxShutdown(){
    if(g_dx.ctx){g_dx.ctx->ClearState();g_dx.ctx->Flush();}
    auto release=[](auto*& value){if(value){value->Release();value=nullptr;}};
    release(g_dx.fsSampler);release(g_dx.premultPs);release(g_dx.premultVs);release(g_dx.sceneSrv);release(g_dx.sceneRtv);release(g_dx.sceneTex);release(g_dx.rtv);release(g_dx.swap);
    release(g_dx.dcompVisual);release(g_dx.dcompTarget);release(g_dx.dcompDevice);
    release(g_dx.ctx);release(g_dx.device);
}
}
