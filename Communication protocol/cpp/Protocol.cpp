#include "Protocol.hpp"
#include <windows.h>
#include <bcrypt.h>
#include <stdexcept>

namespace bridge::protocol {
namespace {
void checked(NTSTATUS status) {
    if (status < 0) throw std::runtime_error("Windows cryptography operation failed.");
}
unsigned char nibble(char c) {
    if (c >= '0' && c <= '9') return static_cast<unsigned char>(c - '0');
    if (c >= 'a' && c <= 'f') return static_cast<unsigned char>(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return static_cast<unsigned char>(c - 'A' + 10);
    throw std::runtime_error("Expected a hexadecimal token or proof. Configuration tokens must contain exactly 64 hex characters.");
}
struct Algorithm {
    BCRYPT_ALG_HANDLE handle = nullptr;
    ~Algorithm() { if (handle) BCryptCloseAlgorithmProvider(handle, 0); }
};
struct Hash {
    BCRYPT_HASH_HANDLE handle = nullptr;
    ~Hash() { if (handle) BCryptDestroyHash(handle); }
};
}
std::vector<unsigned char> decodeHex(const std::string& input, std::size_t bytes) {
    if (input.size() != bytes * 2) throw std::runtime_error("Invalid hexadecimal length; expected 64 hex characters.");
    std::vector<unsigned char> result(bytes);
    for (std::size_t i = 0; i < bytes; ++i)
        result[i] = static_cast<unsigned char>((nibble(input[2 * i]) << 4) | nibble(input[2 * i + 1]));
    return result;
}
std::string encodeHex(const std::vector<unsigned char>& input) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(input.size() * 2);
    for (auto c : input) { result += digits[c >> 4]; result += digits[c & 15]; }
    return result;
}
std::string randomNonce() {
    std::vector<unsigned char> value(32);
    checked(BCryptGenRandom(nullptr, value.data(), static_cast<ULONG>(value.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG));
    return encodeHex(value);
}
std::string hmac(const std::vector<unsigned char>& key, const std::string& message) {
    Algorithm algorithm;
    checked(BCryptOpenAlgorithmProvider(&algorithm.handle, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG));
    ULONG objectBytes = 0, copied = 0;
    checked(BCryptGetProperty(algorithm.handle, BCRYPT_OBJECT_LENGTH,
        reinterpret_cast<PUCHAR>(&objectBytes), sizeof(objectBytes), &copied, 0));
    std::vector<unsigned char> object(objectBytes);
    Hash hash;
    checked(BCryptCreateHash(algorithm.handle, &hash.handle, object.data(), objectBytes,
        const_cast<PUCHAR>(key.data()), static_cast<ULONG>(key.size()), 0));
    checked(BCryptHashData(hash.handle, reinterpret_cast<PUCHAR>(const_cast<char*>(message.data())),
        static_cast<ULONG>(message.size()), 0));
    std::vector<unsigned char> digest(32);
    checked(BCryptFinishHash(hash.handle, digest.data(), static_cast<ULONG>(digest.size()), 0));
    return encodeHex(digest);
}
bool constantTimeEqual(const std::string& left, const std::string& right) {
    if (left.size() != right.size()) return false;
    unsigned char difference = 0;
    for (std::size_t i = 0; i < left.size(); ++i)
        difference |= static_cast<unsigned char>(left[i] ^ right[i]);
    return difference == 0;
}
std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> parts;
    std::size_t begin = 0;
    for (;;) {
        const auto end = line.find('\t', begin);
        parts.push_back(line.substr(begin, end == std::string::npos ? end : end - begin));
        if (end == std::string::npos) return parts;
        begin = end + 1;
    }
}
bool validAdapter(const std::string& adapter) {
    return !adapter.empty() && adapter.size() <= 64 &&
        adapter.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") == std::string::npos;
}
}
