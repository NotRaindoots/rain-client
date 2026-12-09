#pragma once
#include "core/util.h"
struct ID3D11Device; struct ID3D11DeviceContext; struct IDXGISwapChain1;
struct ID3D11RenderTargetView; struct ID3D11Texture2D; struct ID3D11ShaderResourceView;
struct ID3D11VertexShader; struct ID3D11PixelShader; struct ID3D11SamplerState;
struct IDCompositionDevice; struct IDCompositionTarget; struct IDCompositionVisual;
namespace rain::overlay {
enum class Mode { Overlay, External, Web };
struct State { Mode mode=Mode::External; HWND hwnd=nullptr,gameHwnd=nullptr; DWORD gamePid=0,wantPid=0; int width=1280,height=720; bool closing=false,gameFocused=false; std::wstring status; };
extern State g_state;
struct GameInstance { HWND hwnd=nullptr; DWORD pid=0; std::wstring title; };
std::vector<GameInstance> findGameWindows();
HWND findGameWindowPid(DWORD pid,DWORD* found=nullptr);
bool createOverlayWindow(const wchar_t* title,const wchar_t* className=L"RAINUiWindow");
void setClickThrough(bool on);
void trackGameWindow();
struct Dx11 {
 ID3D11Device* device=nullptr; ID3D11DeviceContext* ctx=nullptr; IDXGISwapChain1* swap=nullptr;
 ID3D11RenderTargetView* rtv=nullptr; IDCompositionDevice* dcompDevice=nullptr; IDCompositionTarget* dcompTarget=nullptr; IDCompositionVisual* dcompVisual=nullptr;
 ID3D11Texture2D* sceneTex=nullptr; ID3D11RenderTargetView* sceneRtv=nullptr; ID3D11ShaderResourceView* sceneSrv=nullptr;
 ID3D11VertexShader* premultVs=nullptr; ID3D11PixelShader* premultPs=nullptr; ID3D11SamplerState* fsSampler=nullptr;
 bool transparent=false; int width=0,height=0;
};
extern Dx11 g_dx;
bool dxInit(bool transparent); void dxResize(); void dxBeginFrame(); void dxEndFrame(); void dxShutdown();
}
