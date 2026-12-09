#include "Configuration.hpp"
#include "Protocol.hpp"
#include <windows.h>
#include <sddl.h>
#include <fstream>
#include <map>
#include <stdexcept>

namespace bridge {
namespace {
std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}
}

std::filesystem::path defaultConfigurationPath() {
    wchar_t localAppData[32768];
    const auto count = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, 32768);
    if (count == 0 || count >= 32768) {
        throw std::runtime_error("LOCALAPPDATA is unavailable. Pass --config with an absolute file path.");
    }
    return std::filesystem::path(localAppData) / L"FabricBridge" / L"bridge.properties";
}

Configuration readConfiguration(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open configuration. Run Configuration/Initialize-Configuration.ps1, or pass --config PATH.");
    std::map<std::string, std::string> properties;
    std::string line;
    std::size_t total = 0;
    while (std::getline(input, line)) {
        total += line.size() + 1;
        if (total > 4096) throw std::runtime_error("Configuration exceeds 4096 bytes.");
        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == '!') continue;
        const auto equals = line.find('=');
        if (equals == std::string::npos) throw std::runtime_error("Invalid configuration: expected key=value.");
        const auto key = trim(line.substr(0, equals));
        if (key != "port" && key != "token") throw std::runtime_error("Unknown configuration key. Supported keys: port, token.");
        if (!properties.emplace(key, trim(line.substr(equals + 1))).second)
            throw std::runtime_error("Duplicate configuration key: " + key);
    }
    if (!input.eof()) throw std::runtime_error("Failed to read configuration.");
    if (properties.count("token") == 0) throw std::runtime_error("Missing token. Run Configuration/Initialize-Configuration.ps1.");
    Configuration config;
    config.path = path;
    config.token = protocol::decodeHex(properties.at("token"), 32);
    if (properties.count("port")) {
        const auto& port = properties.at("port");
        if (port.empty() || port.find_first_not_of("0123456789") != std::string::npos || port.size() > 5)
            throw std::runtime_error("Port must be an integer between 1024 and 65535.");
        const auto number = std::stoul(port);
        if (number < 1024 || number > 65535) throw std::runtime_error("Port must be between 1024 and 65535.");
        config.port = static_cast<std::uint16_t>(number);
    }
    return config;
}

Configuration initializeConfiguration(const std::filesystem::path& source) {
    const auto path = std::filesystem::absolute(source).lexically_normal();
    if (std::filesystem::exists(path)) return readConfiguration(path);
    std::filesystem::create_directories(path.parent_path());
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) throw std::runtime_error("Cannot read the current Windows user for configuration security.");
    DWORD length = 0; GetTokenInformation(token, TokenUser, nullptr, 0, &length);
    std::vector<unsigned char> user(length);
    const bool queried = GetTokenInformation(token, TokenUser, user.data(), length, &length) != FALSE;
    CloseHandle(token);
    if (!queried) throw std::runtime_error("Cannot determine configuration ownership.");
    wchar_t* sid = nullptr;
    if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid, &sid)) throw std::runtime_error("Cannot encode the configuration owner.");
    const std::wstring sddl = L"O:" + std::wstring(sid) + L"D:P(A;;FA;;;" + sid + L")";
    LocalFree(sid);
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &descriptor, nullptr))
        throw std::runtime_error("Cannot create an owner-only configuration ACL.");
    const auto content = "port=39847\ntoken=" + protocol::randomNonce() + "\n";
    SECURITY_ATTRIBUTES attributes{sizeof(SECURITY_ATTRIBUTES), descriptor, FALSE};
    const auto file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, &attributes, CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr);
    const auto createError = GetLastError(); LocalFree(descriptor);
    if (file == INVALID_HANDLE_VALUE) {
        if (createError == ERROR_FILE_EXISTS || createError == ERROR_ALREADY_EXISTS) return readConfiguration(path);
        throw std::runtime_error("Cannot create the launcher configuration. Check folder permissions or pass --config PATH.");
    }
    DWORD written = 0;
    const bool saved = WriteFile(file, content.data(), static_cast<DWORD>(content.size()), &written, nullptr) && written == content.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (!saved) { DeleteFileW(path.c_str()); throw std::runtime_error("Could not save the launcher configuration."); }
    return readConfiguration(path);
}
}
