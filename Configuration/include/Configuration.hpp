#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace bridge {
struct Configuration {
    std::uint16_t port = 39847;
    std::vector<unsigned char> token;
    std::filesystem::path path;
};
std::filesystem::path defaultConfigurationPath();
Configuration readConfiguration(const std::filesystem::path& path);
// Creates a missing file with an owner-only DACL before writing any secret bytes.
Configuration initializeConfiguration(const std::filesystem::path& path);
}
