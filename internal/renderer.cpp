// Normal JNI library. The Java game adapter calls this on Minecraft's render
// thread immediately before the window swaps; no native process mapper is used.
#include "internal/internal.h"
#include "internal/blur.h"
#include "core/client.h"
#include "imgui.h"
#include "backends/imgui_impl_opengl3.h"
#include "backends/imgui_impl_win32.h"
#include <GL/gl.h>
#include <jni.h>

namespace rain::internal {
void drawGameplayPreview();
bool g_ready=false;
HWND g_hwnd=nullptr;
namespace {
ImGuiContext* context=nullptr;
DWORD renderThread=0;
bool platformReady=false,rendererReady=false;
HDC renderDc=nullptr;
HGLRC renderingContext=nullptr;
struct ContextGuard {
    HDC previousDc=wglGetCurrentDC();
    HGLRC previousContext=wglGetCurrentContext();
    ContextGuard(){if(previousContext)glFlush();if(!wglMakeCurrent(renderDc,renderingContext))throw std::runtime_error("Could not select the GUI's OpenGL context.");}
    ~ContextGuard(){glFlush();wglMakeCurrent(previousDc,previousContext);}
};
struct UnpackGuard {
    static constexpr GLenum ids[]={GL_UNPACK_SWAP_BYTES,GL_UNPACK_LSB_FIRST,GL_UNPACK_ROW_LENGTH,GL_UNPACK_SKIP_ROWS,GL_UNPACK_SKIP_PIXELS,GL_UNPACK_ALIGNMENT,0x806E,0x806D};
    static constexpr GLint defaults[]={0,0,0,0,0,4,0,0};
    GLint saved[8]{};
    UnpackGuard(){for(int i=0;i<8;i++){glGetIntegerv(ids[i],&saved[i]);glPixelStorei(ids[i],defaults[i]);}}
    ~UnpackGuard(){for(int i=0;i<8;i++)glPixelStorei(ids[i],saved[i]);}
};
void requireRenderThread(){if(GetCurrentThreadId()!=renderThread || !wglGetCurrentContext()) throw std::runtime_error("The internal GUI requires Minecraft's OpenGL render thread.");}
}
bool startUi() {
    if(g_ready) return true;
    if(!wglGetCurrentContext()) throw std::runtime_error("Minecraft's OpenGL context is not ready. Wait for the title screen and retry.");
    g_hwnd=WindowFromDC(wglGetCurrentDC());
    if(!g_hwnd) throw std::runtime_error("Minecraft's window was not found.");
    renderThread=GetCurrentThreadId();
    renderDc=wglGetCurrentDC();
    using CreateContext=HGLRC(WINAPI*)(HDC,HGLRC,const int*);
    auto create=reinterpret_cast<CreateContext>(wglGetProcAddress("wglCreateContextAttribsARB"));
    const int attributes[]={0x2091,3,0x2092,3,0x9126,1,0};
    renderingContext=create?create(renderDc,nullptr,attributes):wglCreateContext(renderDc);
    if(!renderingContext)throw std::runtime_error("Could not create a separate OpenGL context for the internal UI.");
    try {
        ContextGuard rendering;
        IMGUI_CHECKVERSION(); context=ImGui::CreateContext();
        menu::applyTheme();
        platformReady=ImGui_ImplWin32_Init(g_hwnd); rendererReady=ImGui_ImplOpenGL3_Init("#version 150");
        if(!platformReady || !rendererReady) throw std::runtime_error("Could not initialize the internal GUI renderer.");
        client().init(); client().menuBackdropControl=true;
        if(!installWndProc(g_hwnd)) throw std::runtime_error("Could not connect the internal GUI to the game window.");
        g_ready=true; return true;
    } catch(...) { stopUi(); throw; }
}
int renderUi() {
    if(!g_ready) return 0;
    requireRenderThread(); ContextGuard rendering; ImGui::SetCurrentContext(context);
    UnpackGuard unpack;
    ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
    client().frame(); drawGameplayPreview(); menu::render();
    const float alpha=menu::backdropAlpha();
    const auto background=client().preferences().enumVal("options-menu-background");
    if(alpha>0.004f && background!="See Through") {
        const auto size=ImGui::GetIO().DisplaySize;
        blur::ensure(static_cast<int>(size.x),static_cast<int>(size.y));
        blur::drawBackdrop(background=="Blur"?.18f:1.f,alpha,static_cast<int>(client().preferences().fval("options-menu-blur")));
    }
    ImGui::Render(); ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    return (client().menuOpen.load()?1:0) | (client().selfDestructRequested.load()?2:0);
}
void stopUi() {
    if(!context && !renderingContext) return;
    requireRenderThread();g_ready=false;removeWndProc();
    {
        ContextGuard rendering;
        if(context){
            ImGui::SetCurrentContext(context);
            try { client().shutdown(); } catch(const std::exception& exception) { dlogf("GUI preferences: %s",exception.what()); }
            blur::shutdown();
            if(rendererReady)ImGui_ImplOpenGL3_Shutdown();if(platformReady)ImGui_ImplWin32_Shutdown();ImGui::DestroyContext(context);
        }
    }
    if(renderingContext)wglDeleteContext(renderingContext);
    renderingContext=nullptr;renderDc=nullptr;rendererReady=false;platformReady=false;context=nullptr;g_hwnd=nullptr;
}
}
namespace {
std::vector<float> previewLines;
std::vector<jint> previewColors;
void fail(JNIEnv* env,const std::exception& error){auto type=env->FindClass("java/lang/IllegalStateException");if(type)env->ThrowNew(type,error.what());}
class JniRuntime final : public rain::RuntimeSink {
    JNIEnv* env; jobject target; jmethodID method;
public:
    JniRuntime(JNIEnv* e,jobject t):env(e),target(t){auto cls=env->GetObjectClass(target);method=env->GetMethodID(cls,"dispatch","(Ljava/lang/String;ILjava/lang/String;)V");env->DeleteLocalRef(cls);if(!method)throw std::runtime_error("Gameplay dispatch method is missing.");}
    void dispatch(const std::string& id,int phase,const nlohmann::json& settings) override {
        auto name=env->NewStringUTF(id.c_str());auto json=env->NewStringUTF(settings.dump().c_str());
        env->CallVoidMethod(target,method,name,phase,json);env->DeleteLocalRef(name);env->DeleteLocalRef(json);
        if(env->ExceptionCheck())throw std::runtime_error("Gameplay callback failed.");
    }
};
}
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM*,void*) { return JNI_VERSION_1_8; }
extern "C" JNIEXPORT void JNICALL Java_dev_fabricbridge_ui_NativeUi_start(JNIEnv* env,jclass) {
    try {rain::internal::startUi();}catch(const std::exception& e){fail(env,e);}
}
extern "C" JNIEXPORT jint JNICALL Java_dev_fabricbridge_ui_NativeUi_render(JNIEnv* env,jclass) {
    try{return rain::internal::renderUi();}catch(const std::exception& e){fail(env,e);return 0;}
}
extern "C" JNIEXPORT void JNICALL Java_dev_fabricbridge_ui_NativeUi_stop(JNIEnv* env,jclass) {
    try{previewLines.clear();previewColors.clear();rain::internal::stopUi();}catch(const std::exception& e){fail(env,e);}
}
extern "C" JNIEXPORT void JNICALL Java_dev_fabricbridge_ui_NativeUi_tick(JNIEnv* env,jclass,jobject runtime) {
    try{if(rain::internal::g_ready){JniRuntime sink(env,runtime);rain::client().mm().update(sink);}}catch(const std::exception& e){if(!env->ExceptionCheck())fail(env,e);}
}
extern "C" JNIEXPORT void JNICALL Java_dev_fabricbridge_ui_NativeUi_cleanup(JNIEnv* env,jclass,jobject runtime) {
    try{JniRuntime sink(env,runtime);rain::client().mm().cleanup(sink);}catch(const std::exception& e){if(!env->ExceptionCheck())fail(env,e);}
}
extern "C" JNIEXPORT jint JNICALL Java_dev_fabricbridge_ui_NativeUi_moduleCount(JNIEnv*,jclass){return static_cast<jint>(rain::client().mm().modules.size());}
extern "C" JNIEXPORT jstring JNICALL Java_dev_fabricbridge_ui_NativeUi_friends(JNIEnv* env,jclass){
    nlohmann::json names;{std::lock_guard<std::mutex> lock(rain::friends.mtx);names=rain::friends.names;}return env->NewStringUTF(names.dump(-1,' ',false,nlohmann::json::error_handler_t::replace).c_str());
}
extern "C" JNIEXPORT void JNICALL Java_dev_fabricbridge_ui_NativeUi_preview(JNIEnv* env,jclass,jfloatArray lines,jintArray colors){
    const auto n=env->GetArrayLength(colors);if(n>512 || env->GetArrayLength(lines)!=n*4)return;
    previewLines.resize(n*4);previewColors.resize(n);env->GetFloatArrayRegion(lines,0,n*4,previewLines.data());env->GetIntArrayRegion(colors,0,n,previewColors.data());
}
// Called with the native ImGui context selected; positions are framebuffer pixels.
namespace rain::internal {
void drawGameplayPreview(){
    for(size_t i=0;i<previewColors.size();++i){auto p=&previewLines[i*4];auto c=static_cast<uint32_t>(previewColors[i]);
      ImGui::GetBackgroundDrawList()->AddLine({p[0],p[1]},{p[2],p[3]},IM_COL32((c>>16)&255,(c>>8)&255,c&255,(c>>24)&255),1.5f);
    }
}
}
