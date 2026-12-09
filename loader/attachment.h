#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace bridge {
struct GameInstance {
    std::uint32_t pid = 0;
    std::uint64_t created = 0;
    std::string title;
    std::filesystem::path executable;
};
struct LaunchOptions {
    std::filesystem::path java, agent, library;
    std::uint32_t initialPid = 0;
};
enum class LaunchPhase { Idle, Preparing, Attaching, AwaitingConnection, Unloading, Unloaded, Error };
struct LaunchView {
    LaunchPhase phase = LaunchPhase::Idle;
    std::uint32_t pid = 0;
    std::string status = "Start Minecraft, select its instance, then load the client.";
    bool working() const { return phase == LaunchPhase::Preparing || phase == LaunchPhase::Attaching || phase == LaunchPhase::Unloading; }
};
std::vector<GameInstance> findGameInstances();
GameInstance gameInstance(std::uint32_t pid);
std::wstring quoteWindowsArgument(const std::wstring& argument);
std::filesystem::path embeddedAgentPath();
std::filesystem::path embeddedLibraryPath();
std::filesystem::path embeddedPreviewPath();
std::filesystem::path embeddedWebPath();
// The worker only owns its helper process, never the game process.
class Launcher {
public:
    ~Launcher();
    Launcher() = default;
    Launcher(const Launcher&) = delete;
    Launcher& operator=(const Launcher&) = delete;
    void begin(GameInstance target, std::filesystem::path configuration, LaunchOptions options, bool unload = false);
    void requestStop();
    void stop();
    LaunchView snapshot() const;
    static void run(const GameInstance& target, const std::filesystem::path& config, const LaunchOptions& options,
        bool unload, const std::function<void(LaunchPhase, const std::string&)>& progress, const std::atomic<bool>& cancelled);
private:
    mutable std::mutex mutex_;
    std::thread worker_;
    std::atomic<bool> cancelled_{false};
    LaunchView view_;
};
}
