#include "loader/attachment.h"
#include "Configuration.hpp"
#include "Protocol.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <chrono>
#include <cwctype>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>

namespace bridge {
namespace {
using Clock = std::chrono::steady_clock;
struct Handle {
    HANDLE value = nullptr;
    explicit Handle(HANDLE input = nullptr) : value(input) {}
    ~Handle() { if (value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
std::wstring environment(const wchar_t* name) {
    const DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
    if (!size) return {};
    std::wstring result(size, L'\0');
    const auto count = GetEnvironmentVariableW(name, result.data(), size);
    if (!count || count >= size) return {};
    result.resize(count); return result;
}
std::wstring lower(std::wstring value) {
    for (auto& character : value) character = static_cast<wchar_t>(std::towlower(character));
    return value;
}
std::string utf8(const std::wstring& value) {
    const int length = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
    std::string output(length, '\0');
    if (length) WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), output.data(), length, nullptr, nullptr);
    return output;
}
std::uint64_t creationTime(HANDLE process) {
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(process, &created, &exited, &kernel, &user)) throw std::runtime_error("Cannot validate the selected process. Select a game running under your Windows account.");
    return (static_cast<std::uint64_t>(created.dwHighDateTime) << 32) | created.dwLowDateTime;
}
std::filesystem::path processImage(HANDLE process) {
    std::wstring path(32768, L'\0'); DWORD length = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process, 0, path.data(), &length)) throw std::runtime_error("Cannot read the selected process path.");
    path.resize(length); return path;
}
bool java21(const std::filesystem::path& executable) {
    std::error_code error;
    const auto path = std::filesystem::weakly_canonical(executable, error);
    if (error || !std::filesystem::is_regular_file(path, error)) return false;
    std::ifstream input(path.parent_path().parent_path() / L"release");
    const std::string release((std::istreambuf_iterator<char>(input)), {});
    return release.find("JAVA_VERSION=\"21.") != std::string::npos && release.find("jdk.attach") != std::string::npos
        && (release.find("OS_ARCH=\"x86_64\"") != std::string::npos || release.find("OS_ARCH=\"amd64\"") != std::string::npos);
}
std::filesystem::path findJava(const GameInstance& target, const LaunchOptions& options) {
    if (!options.java.empty()) {
        if (!java21(options.java)) throw std::runtime_error("The selected Java executable must belong to a Windows x64 JDK 21 with jdk.attach.");
        return std::filesystem::absolute(options.java);
    }
    std::vector<std::filesystem::path> candidates;
    const auto javaHome = environment(L"JAVA_HOME");
    if (!javaHome.empty()) candidates.push_back(std::filesystem::path(javaHome) / L"bin" / L"java.exe");
    candidates.push_back(target.executable.parent_path() / L"java.exe");
    const std::filesystem::path programFiles(environment(L"ProgramFiles"));
    for (const auto* vendor : {L"Eclipse Adoptium", L"Microsoft", L"Java", L"Zulu"}) {
        std::error_code error;
        const auto root = programFiles / vendor;
        for (std::filesystem::directory_iterator item(root, error), end; !error && item != end; item.increment(error)) {
            if (item->is_directory(error)) candidates.push_back(item->path() / L"bin" / L"java.exe");
        }
    }
    wchar_t found[32768];
    const DWORD size = SearchPathW(nullptr, L"java.exe", nullptr, 32768, found, nullptr);
    if (size && size < 32768) candidates.emplace_back(found);
    for (const auto& candidate : candidates) if (java21(candidate)) return std::filesystem::absolute(candidate);
    throw std::runtime_error("JDK 21 was not found. Install a Windows x64 JDK 21, set JAVA_HOME, or start the loader with --java PATH.");
}
std::string sha256(const unsigned char* bytes, DWORD length) {
    BCRYPT_ALG_HANDLE algorithm = nullptr; BCRYPT_HASH_HANDLE hash = nullptr;
    std::vector<unsigned char> digest(32);
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) throw std::runtime_error("Cannot initialize agent verification.");
    const bool success = BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) >= 0 &&
        BCryptHashData(hash, const_cast<unsigned char*>(bytes), length, 0) >= 0 && BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0) >= 0;
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if (!success) throw std::runtime_error("Cannot verify the embedded agent.");
    return protocol::encodeHex(digest);
}
std::string helper(const std::filesystem::path& java, const std::vector<std::wstring>& arguments, const std::atomic<bool>& cancelled) {
    SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE rawRead = nullptr, rawWrite = nullptr;
    if (!CreatePipe(&rawRead, &rawWrite, &security, 0)) throw std::runtime_error("Cannot create the attachment helper output pipe.");
    Handle read(rawRead), write(rawWrite);
    if (!SetHandleInformation(read.value, HANDLE_FLAG_INHERIT, 0)) throw std::runtime_error("Cannot secure the helper output pipe.");
    Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (input.value == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot prepare the attachment helper input.");
    SIZE_T attributeSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attributeSize);
    std::vector<unsigned char> attributeData(attributeSize);
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributeData.data());
    if (!InitializeProcThreadAttributeList(attributes, 1, 0, &attributeSize)) throw std::runtime_error("Cannot prepare the attachment helper.");
    HANDLE inherited[] = {write.value, input.value};
    if (!UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited, sizeof(inherited), nullptr, nullptr)) {
        DeleteProcThreadAttributeList(attributes); throw std::runtime_error("Cannot restrict the helper's inherited handles.");
    }
    STARTUPINFOEXW startup{}; startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdOutput = write.value; startup.StartupInfo.hStdError = write.value; startup.StartupInfo.hStdInput = input.value;
    startup.lpAttributeList = attributes;
    std::wstring command = quoteWindowsArgument(java.wstring());
    for (const auto& argument : arguments) command += L" " + quoteWindowsArgument(argument);
    PROCESS_INFORMATION information{};
    const BOOL created = CreateProcessW(java.c_str(), command.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &startup.StartupInfo, &information);
    const auto launchError = GetLastError(); DeleteProcThreadAttributeList(attributes);
    if (!created) throw std::runtime_error("Could not start the JDK attachment helper (Windows error " + std::to_string(launchError) + ").");
    Handle process(information.hProcess), thread(information.hThread);
    CloseHandle(write.value); write.value = nullptr;
    std::string output;
    auto drain = [&] {
        DWORD available = 0;
        while (PeekNamedPipe(read.value, nullptr, 0, nullptr, &available, nullptr) && available) {
            char buffer[2048]; DWORD received = 0;
            if (!ReadFile(read.value, buffer, std::min<DWORD>(available, sizeof(buffer)), &received, nullptr) || !received) break;
            if (output.size() < 65536) output.append(buffer, std::min<std::size_t>(received, 65536 - output.size()));
        }
    };
    const auto deadline = Clock::now() + std::chrono::seconds(20);
    while (WaitForSingleObject(process.value, 50) == WAIT_TIMEOUT) {
        drain();
        if (cancelled || Clock::now() >= deadline) {
            TerminateProcess(process.value, 2); WaitForSingleObject(process.value, 2000); drain();
            throw std::runtime_error("Attachment was interrupted; its outcome is unknown. Reconnect to check agent state before retrying.");
        }
    }
    drain(); DWORD code = 1; GetExitCodeProcess(process.value, &code);
    if (code != 0) throw std::runtime_error(output.empty() ? "The attachment helper failed. Check that Minecraft uses Java 21 and permits dynamic agent loading." : output);
    return output;
}
}

std::wstring quoteWindowsArgument(const std::wstring& argument) {
    std::wstring result = L"\""; std::size_t slashes = 0;
    for (const wchar_t character : argument) {
        if (character == L'\\') { ++slashes; continue; }
        result.append(slashes * (character == L'\"' ? 2 : 1), L'\\'); slashes = 0;
        if (character == L'\"') result += L'\\';
        result += character;
    }
    result.append(slashes * 2, L'\\'); result += L'\"'; return result;
}
GameInstance gameInstance(std::uint32_t pid) {
    if (!pid) throw std::runtime_error("Select a running Minecraft instance first.");
    Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid));
    if (!process.value || WaitForSingleObject(process.value, 0) != WAIT_TIMEOUT) throw std::runtime_error("The selected game has closed or is unavailable. Refresh the instance list.");
    GameInstance target; target.pid = pid; target.created = creationTime(process.value); target.executable = processImage(process.value);
    const auto name = lower(target.executable.filename().wstring());
    if (name != L"java.exe" && name != L"javaw.exe") throw std::runtime_error("The selected process is not a Java Minecraft instance.");
    BOOL wow64 = FALSE;
    if (!IsWow64Process(process.value, &wow64) || wow64) throw std::runtime_error("Select a Windows x64 Minecraft instance.");
    target.title = "Minecraft / PID " + std::to_string(pid); return target;
}
std::vector<GameInstance> findGameInstances() {
    std::map<std::uint32_t, GameInstance> targets;
    EnumWindows([](HWND window, LPARAM context) -> BOOL {
        if (!IsWindowVisible(window)) return TRUE;
        wchar_t title[2048]{}, windowClass[128]{};
        if (!GetWindowTextW(window, title, 2048)) return TRUE;
        GetClassNameW(window, windowClass, 128);
        const auto text = lower(title), type = lower(windowClass);
        if (text.find(L"minecraft") == std::wstring::npos && type.find(L"glfw") == std::wstring::npos && type.find(L"lwjgl") == std::wstring::npos) return TRUE;
        DWORD pid = 0; GetWindowThreadProcessId(window, &pid);
        auto& games = *reinterpret_cast<std::map<std::uint32_t, GameInstance>*>(context);
        if (games.count(pid)) return TRUE;
        try { auto target = gameInstance(pid); target.title = utf8(title); games.emplace(pid, std::move(target)); }
        catch (const std::exception&) { /* Inaccessible/non-Java windows are not selectable targets. */ }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&targets));
    std::vector<GameInstance> result;
    for (auto& target : targets) result.push_back(std::move(target.second));
    return result;
}
std::filesystem::path embeddedPayload(unsigned int id, const wchar_t* filename) {
    const HMODULE module = GetModuleHandleW(nullptr);
    const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
    const HGLOBAL loaded = resource ? LoadResource(module, resource) : nullptr;
    const auto* data = loaded ? static_cast<const unsigned char*>(LockResource(loaded)) : nullptr;
    const DWORD length = resource ? SizeofResource(module, resource) : 0;
    if (!data || !length) throw std::runtime_error("Embedded agent missing. Rebuild with scripts/Build.ps1 or select an agent JAR.");
    const auto root = defaultConfigurationPath().parent_path() / L"rain-ui-payloads" / sha256(data, length);
    std::filesystem::create_directories(root);
    const auto destination = root / filename;
    const auto temporary = root / (L"agent-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::filesystem::path(protocol::randomNonce()).wstring() + L".tmp");
    if (!std::filesystem::exists(destination)) {
        Handle file(CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
        if (file.value == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot write the embedded agent cache.");
        DWORD written = 0;
        const bool saved = WriteFile(file.value, data, length, &written, nullptr) && written == length && FlushFileBuffers(file.value);
        CloseHandle(file.value); file.value = nullptr;
        if (!saved || !MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_WRITE_THROUGH)) {
            std::error_code ignored; std::filesystem::remove(temporary, ignored);
            if (!std::filesystem::exists(destination)) throw std::runtime_error("Cannot install the embedded agent cache.");
        }
    }
    if (std::filesystem::file_size(destination) != length) throw std::runtime_error("The cached agent is damaged. Remove its cache folder and retry.");
    std::ifstream input(destination, std::ios::binary);
    const std::vector<unsigned char> cached((std::istreambuf_iterator<char>(input)), {});
    if (!input.eof() && input.fail()) throw std::runtime_error("Cannot read the cached agent.");
    if (cached.size() != length || !std::equal(cached.begin(), cached.end(), data)) throw std::runtime_error("The cached agent differs from this launcher. Remove its cache folder and retry.");
    return destination;
}
std::filesystem::path embeddedAgentPath() { return embeddedPayload(101,L"rain-ui-agent.jar"); }
std::filesystem::path embeddedLibraryPath() { return embeddedPayload(102,L"rain-ui-internal.dll"); }
std::filesystem::path embeddedPreviewPath() { return embeddedPayload(103,L"rain-ui-preview.exe"); }
std::filesystem::path embeddedWebPath() { return embeddedPayload(104,L"menu-preview.html"); }
Launcher::~Launcher() { stop(); }
void Launcher::requestStop() { cancelled_ = true; }
void Launcher::stop() { requestStop(); if (worker_.joinable()) worker_.join(); }
LaunchView Launcher::snapshot() const { std::lock_guard<std::mutex> lock(mutex_); return view_; }
void Launcher::begin(GameInstance target, std::filesystem::path configuration, LaunchOptions options, bool unload) {
    stop(); cancelled_ = false;
    { std::lock_guard<std::mutex> lock(mutex_); view_ = {LaunchPhase::Preparing, target.pid, "Checking the selected game and agent..."}; }
    worker_ = std::thread([this, target = std::move(target), configuration = std::move(configuration), options = std::move(options), unload] {
        auto progress = [&](LaunchPhase phase, const std::string& status) { std::lock_guard<std::mutex> lock(mutex_); view_.phase = phase; view_.status = status; };
        try { run(target, configuration, options, unload, progress, cancelled_); }
        catch (const std::exception& exception) { progress(LaunchPhase::Error, exception.what()); }
    });
}
void Launcher::run(const GameInstance& target, const std::filesystem::path& config, const LaunchOptions& options,
    bool unload, const std::function<void(LaunchPhase, const std::string&)>& progress, const std::atomic<bool>& cancelled) {
    progress(LaunchPhase::Preparing, "Validating Minecraft and preparing the Java agent...");
    Handle game(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, target.pid));
    if (!game.value || WaitForSingleObject(game.value, 0) != WAIT_TIMEOUT || creationTime(game.value) != target.created)
        throw std::runtime_error("The selected instance changed or closed. Refresh the game list and select it again.");
    if (cancelled) throw std::runtime_error("Attachment cancelled.");
    if (unload) readConfiguration(config); else initializeConfiguration(config);
    const auto java = findJava(target, options);
    const auto jar = options.agent.empty() ? embeddedAgentPath() : std::filesystem::absolute(options.agent).lexically_normal();
    const auto library = options.library.empty() ? embeddedLibraryPath() : std::filesystem::absolute(options.library).lexically_normal();
    if (!std::filesystem::is_regular_file(jar)) throw std::runtime_error("The selected agent JAR was not found. Rebuild it or choose another file.");
    progress(unload ? LaunchPhase::Unloading : LaunchPhase::Attaching, unload ? "Stopping the GUI and removing its render callback..." : "Loading the agent into the selected Minecraft instance...");
    const auto result = helper(java, {L"--add-modules=jdk.attach", L"-Dfile.encoding=UTF-8", L"-cp", jar.wstring(), L"dev.fabricbridge.agent.AttachTool",
        unload ? L"stop" : L"start", std::to_wstring(target.pid), jar.wstring(), std::filesystem::absolute(config).wstring(), library.wstring()}, cancelled);
    const auto confirmation = std::string(unload ? "STOPPED\t" : "READY\t") + std::to_string(target.pid);
    if (result.find(confirmation) == std::string::npos) throw std::runtime_error("The helper exited without confirming the request. Reconnect to check agent state.");
    if (WaitForSingleObject(game.value, 0) != WAIT_TIMEOUT) throw std::runtime_error("Minecraft closed during attachment. Start it again and refresh the instance list.");
    progress(unload ? LaunchPhase::Unloaded : LaunchPhase::AwaitingConnection,
        unload ? "Client stopped and game input restored." : "Client initialized and authenticated. Three modules registered.");
}
}
