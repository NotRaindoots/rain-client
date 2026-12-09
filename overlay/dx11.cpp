// D3D11 + DirectComposition rendering for the overlay/external exe.
//
// Overlay mode: WS_EX_NOREDIRECTIONBITMAP window + premultiplied-alpha
// composition swapchain -> per-pixel transparent overlay over the game.
// ImGui draws straight alpha into an offscreen texture, then a fullscreen
// triangle pass premultiplies it into the backbuffer (DComp wants premult).
//
// External mode: same pipeline, opaque (alpha ignored), solid clear color.
#include "overlay/overlay.h"
#include "core/theme.h"
#include "core/util.h"

#include <d3d11.h>
#include <dxgi1_3.h>
#include <dcomp.h>
#include <dwmapi.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cstring>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dcomp.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "d3dcompiler.lib")

namespace drip::overlay {

Dx11 g_dx;

// Fullscreen triangle from SV_VertexID (no vertex buffers at all).
static const char kPremultVs[] =
    "struct VSOut { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };\n"
    "VSOut main(uint id : SV_VertexID) {\n"
    "  VSOut o;\n"
    "  float2 uv = float2((id << 1) & 2, id & 2);\n"
    "  o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);\n"
    "  o.uv = uv;\n"
    "  return o;\n"
    "}\n";
// Straight alpha -> premultiplied: rgb *= a.
static const char kPremultPs[] =
    "Texture2D tex : register(t0);\n"
    "SamplerState samp : register(s0);\n"
    "float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET {\n"
    "  float4 c = tex.Sample(samp, uv);\n"
    "  return float4(c.rgb * c.a, c.a);\n"
    "}\n";

bool dxInit(bool transparent) {
  g_dx.transparent = transparent;
  HRESULT hr;

  UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
  D3D_FEATURE_LEVEL fl;
  hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, nullptr, 0,
                         D3D11_SDK_VERSION, &g_dx.device, &fl, &g_dx.ctx);
  if (FAILED(hr)) // headless VMs
    hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0,
                          D3D11_SDK_VERSION, &g_dx.device, &fl, &g_dx.ctx);
  if (FAILED(hr)) { dlogf("dx11: D3D11CreateDevice hr=%08lx", (unsigned long)hr); return false; }

  IDXGIDevice* dxgiDev = nullptr;
  if (FAILED(hr = g_dx.device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDev))) {
    dlogf("dx11: QueryInterface(IDXGIDevice) hr=%08lx", (unsigned long)hr);
    return false;
  }

  RECT rc;
  GetClientRect(g_state.hwnd, &rc);
  g_dx.width = std::max(1L, rc.right - rc.left);
  g_dx.height = std::max(1L, rc.bottom - rc.top);

  // factory: via the adapter (device -> factory directly is E_NOINTERFACE on
  // some DXGI versions)
  IDXGIFactory2* factory = nullptr;
  {
    IDXGIAdapter* adapter = nullptr;
    if (FAILED(hr = dxgiDev->GetAdapter(&adapter))) {
      dlogf("dx11: GetAdapter hr=%08lx", (unsigned long)hr);
      dxgiDev->Release();
      return false;
    }
    hr = adapter->GetParent(__uuidof(IDXGIFactory2), (void**)&factory);
    adapter->Release();
    if (FAILED(hr)) {
      dlogf("dx11: adapter->GetParent(factory2) hr=%08lx", (unsigned long)hr);
      dxgiDev->Release();
      return false;
    }
  }

  DXGI_SWAP_CHAIN_DESC1 sc{};
  sc.Width = (UINT)g_dx.width;
  sc.Height = (UINT)g_dx.height;
  sc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  sc.Stereo = FALSE;
  sc.SampleDesc.Count = 1;
  sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sc.BufferCount = 2;
  sc.Scaling = DXGI_SCALING_STRETCH;
  sc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
  sc.AlphaMode = transparent ? DXGI_ALPHA_MODE_PREMULTIPLIED : DXGI_ALPHA_MODE_IGNORE;

  hr = factory->CreateSwapChainForComposition(g_dx.device, &sc, nullptr, &g_dx.swap);
  factory->Release();
  if (FAILED(hr)) {
    dlogf("dx11: CreateSwapChainForComposition hr=%08lx", (unsigned long)hr);
    dxgiDev->Release();
    return false;
  }

  // DComp visual tree bound to our window: the swapchain IS the window content.
  IDCompositionDevice* dcomp = nullptr;
  hr = DCompositionCreateDevice(dxgiDev, __uuidof(IDCompositionDevice), (void**)&dcomp);
  dxgiDev->Release();
  if (FAILED(hr) || !dcomp) { dlogf("dx11: DCompositionCreateDevice hr=%08lx", (unsigned long)hr); return false; }
  g_dx.dcompDevice = dcomp;

  IDCompositionTarget* target = nullptr;
  hr = dcomp->CreateTargetForHwnd(g_state.hwnd, TRUE, &target);
  if (FAILED(hr) || !target) { dlogf("dx11: CreateTargetForHwnd hr=%08lx", (unsigned long)hr); return false; }
  g_dx.dcompTarget = target;

  IDCompositionVisual* visual = nullptr;
  hr = dcomp->CreateVisual(&visual);
  if (FAILED(hr) || !visual) { dlogf("dx11: CreateVisual hr=%08lx", (unsigned long)hr); target->Release(); return false; }
  g_dx.dcompVisual = visual;
  visual->SetContent(g_dx.swap);
  target->SetRoot(visual);
  dcomp->Commit();

  if (transparent) {
    // compile explicitly so a bad shader shows up as readable text in the log
    auto compile = [](const char* src, const char* entry, const char* target, ID3DBlob** out) {
      ID3DBlob* err = nullptr;
      HRESULT h = D3DCompile(src, strlen(src), nullptr, nullptr, nullptr, entry, target, 0, 0, out, &err);
      if (FAILED(h) && err) {
        dlogf("dx11: %s compile failed: %s", target,
              (const char*)err->GetBufferPointer());
      }
      if (err) err->Release();
      return h;
    };
    ID3DBlob* vsBlob = nullptr, *psBlob = nullptr;
    hr = compile(kPremultVs, "main", "vs_4_0", &vsBlob);
    if (FAILED(hr)) { dlogf("dx11: premult VS hr=%08lx", (unsigned long)hr); return false; }
    hr = g_dx.device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &g_dx.premultVs);
    vsBlob->Release();
    if (FAILED(hr)) { dlogf("dx11: CreateVertexShader hr=%08lx", (unsigned long)hr); return false; }
    hr = compile(kPremultPs, "main", "ps_4_0", &psBlob);
    if (FAILED(hr)) { dlogf("dx11: premult PS hr=%08lx", (unsigned long)hr); return false; }
    hr = g_dx.device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &g_dx.premultPs);
    psBlob->Release();
    if (FAILED(hr)) { dlogf("dx11: CreatePixelShader hr=%08lx", (unsigned long)hr); return false; }

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    hr = g_dx.device->CreateSamplerState(&sd, &g_dx.fsSampler);
    if (FAILED(hr)) { dlogf("dx11: sampler hr=%08lx", (unsigned long)hr); return false; }
  }

  dxResize();
  return true;
}

static void releaseScene() {
  if (g_dx.sceneSrv) { g_dx.sceneSrv->Release(); g_dx.sceneSrv = nullptr; }
  if (g_dx.sceneRtv) { g_dx.sceneRtv->Release(); g_dx.sceneRtv = nullptr; }
  if (g_dx.sceneTex) { g_dx.sceneTex->Release(); g_dx.sceneTex = nullptr; }
  if (g_dx.rtv) { g_dx.rtv->Release(); g_dx.rtv = nullptr; }
}

void dxResize() {
  if (!g_dx.swap) return;
  releaseScene();
  g_dx.ctx->OMSetRenderTargets(0, nullptr, nullptr);
  g_dx.swap->ResizeBuffers(0, (UINT)g_dx.width, (UINT)g_dx.height, DXGI_FORMAT_UNKNOWN, 0);

  ID3D11Texture2D* back = nullptr;
  if (SUCCEEDED(g_dx.swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back))) {
    g_dx.device->CreateRenderTargetView(back, nullptr, &g_dx.rtv);
    back->Release();
  }

  if (g_dx.transparent) {
    D3D11_TEXTURE2D_DESC td{};
    td.Width = (UINT)g_dx.width;
    td.Height = (UINT)g_dx.height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (SUCCEEDED(g_dx.device->CreateTexture2D(&td, nullptr, &g_dx.sceneTex))) {
      g_dx.device->CreateRenderTargetView(g_dx.sceneTex, nullptr, &g_dx.sceneRtv);
      g_dx.device->CreateShaderResourceView(g_dx.sceneTex, nullptr, &g_dx.sceneSrv);
    }
  }
  g_dx.dcompDevice->Commit();
}

void dxBeginFrame() {
  ID3D11DeviceContext* ctx = g_dx.ctx;
  if (g_dx.transparent && g_dx.sceneRtv) {
    float clear[4] = {0.f, 0.f, 0.f, 0.f};
    ctx->ClearRenderTargetView(g_dx.sceneRtv, clear);
    ctx->OMSetRenderTargets(1, &g_dx.sceneRtv, nullptr);
  } else if (g_dx.rtv) {
    // external: the theme's deep background, opaque
    uint32_t bg = theme::BG0;
    float clear[4] = {theme::b(bg), theme::g(bg), theme::r(bg), 1.f};
    ctx->ClearRenderTargetView(g_dx.rtv, clear);
    ctx->OMSetRenderTargets(1, &g_dx.rtv, nullptr);
  }
}

void dxEndFrame() {
  ID3D11DeviceContext* ctx = g_dx.ctx;

  if (g_dx.transparent && g_dx.sceneSrv && g_dx.rtv && g_dx.premultPs && g_dx.premultVs) {
    D3D11_VIEWPORT vp{0.f, 0.f, (FLOAT)g_dx.width, (FLOAT)g_dx.height, 0.f, 1.f};
    ctx->RSSetViewports(1, &vp);
    ctx->OMSetRenderTargets(1, &g_dx.rtv, nullptr);
    ctx->IASetInputLayout(nullptr);
    ctx->IASetVertexBuffers(0, 0, nullptr, nullptr, nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(g_dx.premultVs, nullptr, 0);
    ctx->PSSetShader(g_dx.premultPs, nullptr, 0);
    ID3D11ShaderResourceView* srv = g_dx.sceneSrv;
    ctx->PSSetShaderResources(0, 1, &srv);
    ID3D11SamplerState* samp = g_dx.fsSampler;
    ctx->PSSetSamplers(0, 1, &samp);
    ctx->Draw(3, 0);
    ID3D11ShaderResourceView* none = nullptr;
    ctx->PSSetShaderResources(0, 1, &none); // unbind before next frame's write
  }

  g_dx.swap->Present(1, 0);
  g_dx.dcompDevice->Commit();
}

} // namespace drip::overlay
