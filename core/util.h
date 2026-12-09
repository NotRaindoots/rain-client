#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cctype>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <stdexcept>
#include <vector>

namespace drip {
namespace fs = std::filesystem;
inline uint64_t nowMs() { return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
inline std::string lower(std::string s) { for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c))); return s; }
inline bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }
inline std::string trim(const std::string& s) { const auto a=s.find_first_not_of(" \t\r\n"); return a==std::string::npos ? std::string{} : s.substr(a,s.find_last_not_of(" \t\r\n")-a+1); }
inline fs::path dataDir() {
    wchar_t isolated[32768]{};DWORD isolatedLength=GetEnvironmentVariableW(L"DRIP_UI_DATA_DIR",isolated,32768);
    if(isolatedLength && isolatedLength<32768){fs::create_directories(isolated);return fs::path(isolated);}
    wchar_t path[32768]{}; DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",path,32768);
    if(!n || n>=32768) throw std::runtime_error("LOCALAPPDATA is unavailable.");
    auto directory=fs::path(path)/L"DRIP-UI"; fs::create_directories(directory); return directory;
}
inline std::string readFile(const fs::path& path) { std::ifstream in(path,std::ios::binary); return {std::istreambuf_iterator<char>(in),{}}; }
inline void writeFile(const fs::path& path,const std::string& value) {
    fs::create_directories(path.parent_path()); auto temporary=path; temporary+=L".tmp";
    { std::ofstream out(temporary,std::ios::binary|std::ios::trunc); out.write(value.data(),static_cast<std::streamsize>(value.size())); if(!out) throw std::runtime_error("Cannot save UI preferences."); }
    if(!MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) throw std::runtime_error("Cannot replace UI preferences.");
}
inline void dlogf(const char* format,...) { char message[2048]; va_list args; va_start(args,format); vsnprintf_s(message,sizeof(message),_TRUNCATE,format,args); va_end(args); OutputDebugStringA(message); OutputDebugStringA("\n"); }
}
