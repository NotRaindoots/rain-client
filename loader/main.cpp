#include "loader/ui.h"
#include "loader/attachment.h"
#include "overlay/overlay.h"
#include "Configuration.hpp"
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#include <shellapi.h>
#include <iostream>
#include <thread>

namespace drip::loader {
namespace {
bridge::LaunchOptions options;
std::filesystem::path configuration;
std::atomic<bool> cancelled{false},working{false};
std::thread worker;

void work(DWORD pid) {
    try {
        const auto target=bridge::gameInstance(pid);
        bridge::Launcher::run(target,configuration,options,false,
            [](bridge::LaunchPhase,const std::string& status){g_ui.setStatus(status);},cancelled);
        g_ui.setStatus("injected. open the menu with Right Shift.");
        g_ui.successAtMs=nowMs();g_ui.phase=Phase::Success;
    }catch(const std::exception& failure){g_ui.setStatus(failure.what(),"Choose the target and click FAILED to retry.");g_ui.phase=Phase::Failed;}
    working=false;
}
int run() {
    using namespace overlay;
    g_state.width=500;g_state.height=570;g_state.mode=overlay::Mode::External;
    if(!createOverlayWindow(L"RAIN Loader",L"DRIPLoaderUi"))throw std::runtime_error("Could not create the loader window.");
    auto style=GetWindowLongPtrW(g_state.hwnd,GWL_STYLE);SetWindowLongPtrW(g_state.hwnd,GWL_STYLE,style&~(WS_SIZEBOX|WS_MAXIMIZEBOX));
    SetWindowPos(g_state.hwnd,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    if(!dxInit(false))throw std::runtime_error("DirectX 11 initialization failed.");
    IMGUI_CHECKVERSION();ImGui::CreateContext();uiInitFonts();ImGui_ImplWin32_Init(g_state.hwnd);ImGui_ImplDX11_Init(g_dx.device,g_dx.ctx);
    while(!g_state.closing && !g_ui.requestQuit.load()){
        MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){if(message.message==WM_QUIT)g_state.closing=true;TranslateMessage(&message);DispatchMessageW(&message);}
        if(g_state.closing)break;
        if(g_ui.phase==Phase::Working && !working.exchange(true)){
            if(worker.joinable())worker.join();
            worker=std::thread(work,g_ui.targetPid.load());
        }
        if(IsIconic(g_state.hwnd)){Sleep(20);continue;}
        if(g_dx.width!=g_state.width || g_dx.height!=g_state.height){g_dx.width=std::max(1,g_state.width);g_dx.height=std::max(1,g_state.height);dxResize();}
        dxBeginFrame();ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ImGui::NewFrame();uiRender();ImGui::Render();ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());dxEndFrame();
    }
    cancelled=true;if(worker.joinable())worker.join();
    ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();dxShutdown();DestroyWindow(g_state.hwnd);return 0;
}
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    using namespace drip::loader;
    bool commandLine=false;
    try {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        bool attach=false,unload=false,extract=false,extractLibrary=false,list=false;
        for(int i=1;i<argc;i++) {
            std::wstring arg=argv[i];
            if(arg==L"--config" && i+1<argc)configuration=argv[++i];
            else if(arg==L"--java" && i+1<argc)options.java=argv[++i];
            else if(arg==L"--agent" && i+1<argc)options.agent=argv[++i];
            else if(arg==L"--library" && i+1<argc)options.library=argv[++i];
            else if((arg==L"--pid" || arg==L"--attach" || arg==L"--unload") && i+1<argc){g_ui.targetPid=std::stoul(argv[++i]);attach=arg==L"--attach";unload=arg==L"--unload";commandLine=attach || unload;}
            else if(arg==L"--extract-agent"){extract=true;commandLine=true;}
            else if(arg==L"--extract-internal"){extractLibrary=true;commandLine=true;}
            else if(arg==L"--list-games"){list=true;commandLine=true;}
            else if(arg==L"--mode" && i+1<argc){if(std::wstring(argv[++i])!=L"internal")throw std::runtime_error("This loader only supports Internal mode.");g_ui.phase=Phase::Working;g_ui.workStartMs=drip::nowMs();}
            else throw std::runtime_error("Unknown or incomplete option. Use --pid N, --attach N, --unload N, --config PATH, --java PATH or --extract-agent.");
        }
        LocalFree(argv);
        if(extract){std::cout<<bridge::embeddedAgentPath().u8string()<<std::endl;return 0;}
        if(extractLibrary){std::cout<<bridge::embeddedLibraryPath().u8string()<<std::endl;return 0;}
        if(list){for(const auto& game:bridge::findGameInstances())std::cout<<game.pid<<'\t'<<game.title<<std::endl;return 0;}
        if(configuration.empty())configuration=bridge::defaultConfigurationPath();
        configuration=std::filesystem::absolute(configuration).lexically_normal();
        if(attach || unload){bridge::Launcher::run(bridge::gameInstance(g_ui.targetPid.load()),configuration,options,unload,
            [](bridge::LaunchPhase,const std::string& status){std::cout<<status<<std::endl;},cancelled);return 0;}
        return run();
    }catch(const std::exception& failure){std::cerr<<failure.what()<<std::endl;if(!commandLine)MessageBoxA(nullptr,failure.what(),"RAIN Loader",MB_OK|MB_ICONERROR);return 1;}
}
