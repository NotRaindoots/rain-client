#include "overlay/overlay.h"
#include "internal/internal.h"
#include "core/client.h"
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#include <shellapi.h>

int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    using namespace rain;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    std::wstring webFile;
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    for(int i=1;i<argc;i++) {
        std::wstring argument=argv[i];
        if(argument==L"--overlay")overlay::g_state.mode=overlay::Mode::Overlay;
        else if(argument==L"--web")overlay::g_state.mode=overlay::Mode::Web;
        else if(argument==L"--pid" && i+1<argc)overlay::g_state.wantPid=std::stoul(argv[++i]);
        else if(argument==L"--web-file" && i+1<argc)webFile=argv[++i];
    }
    LocalFree(argv);
    const bool transparent=overlay::g_state.mode==overlay::Mode::Overlay;
    if(overlay::g_state.wantPid) {
        overlay::g_state.gameHwnd=overlay::findGameWindowPid(overlay::g_state.wantPid,&overlay::g_state.gamePid);
        if(!overlay::g_state.gameHwnd)return 1;
    }
    if(!overlay::createOverlayWindow(L"RAIN UI Preview") || !overlay::dxInit(transparent))return 1;
    IMGUI_CHECKVERSION();ImGui::CreateContext();internal::menu::applyTheme();client().init();
    ImGui_ImplWin32_Init(overlay::g_state.hwnd);ImGui_ImplDX11_Init(overlay::g_dx.device,overlay::g_dx.ctx);
    if(!webFile.empty())ShellExecuteW(nullptr,L"open",webFile.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    while(!overlay::g_state.closing) {
        MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){if(message.message==WM_QUIT)overlay::g_state.closing=true;TranslateMessage(&message);DispatchMessageW(&message);}
        if(overlay::g_state.closing)break;
        if(overlay::g_state.wantPid && !IsWindow(overlay::g_state.gameHwnd))break;
        if(transparent){
            overlay::trackGameWindow();
            const bool focused=GetForegroundWindow()==overlay::g_state.gameHwnd || GetForegroundWindow()==overlay::g_state.hwnd;
            if(focused)client().handleKey(keys::K_RIGHT_SHIFT,(GetAsyncKeyState(VK_RSHIFT)&0x8000)!=0);else client().clearKeys();
            overlay::setClickThrough(!client().menuOpen.load());
        }
        if(overlay::g_dx.width!=overlay::g_state.width || overlay::g_dx.height!=overlay::g_state.height){overlay::g_dx.width=std::max(1,overlay::g_state.width);overlay::g_dx.height=std::max(1,overlay::g_state.height);overlay::dxResize();}
        if(IsIconic(overlay::g_state.hwnd)){Sleep(20);continue;}
        overlay::dxBeginFrame();ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ImGui::NewFrame();
        client().frame();internal::menu::render();ImGui::Render();ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());overlay::dxEndFrame();
        if(client().selfDestructRequested.load())break;
    }
    client().shutdown();ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();overlay::dxShutdown();DestroyWindow(overlay::g_state.hwnd);return 0;
}
