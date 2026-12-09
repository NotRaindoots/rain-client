#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace bridge::protocol {
inline constexpr int version = 1;
inline constexpr std::size_t maxFrame = 512;
std::vector<unsigned char> decodeHex(const std::string& input, std::size_t bytes);
std::string encodeHex(const std::vector<unsigned char>& input);
std::string randomNonce();
std::string hmac(const std::vector<unsigned char>& key, const std::string& message);
bool constantTimeEqual(const std::string& left, const std::string& right);
std::vector<std::string> split(const std::string& line);
bool validAdapter(const std::string& adapter);
}
