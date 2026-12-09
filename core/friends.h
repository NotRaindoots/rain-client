// RAIN friend list -- shared by every mode (internal JNI, external agent, web).
// Thread-safe: mutated from the render thread (middle-click) and read by the
// WebGUI / pusher threads.
#pragma once
#include "core/util.h"
#include <vector>
#include <string>
#include <mutex>

namespace rain {

struct FriendList {
  std::vector<std::string> names;
  mutable std::mutex mtx;

  bool isFriend(const std::string& n) const {
    std::string ln = lower(n);
    std::lock_guard<std::mutex> lk(mtx);
    for (auto& f : names) if (lower(f) == ln) return true;
    return false;
  }
  void add(const std::string& n) {
    std::string ln = lower(n);
    std::lock_guard<std::mutex> lk(mtx);
    for (auto& f : names) if (lower(f) == ln) return; // already present
    names.push_back(n);
  }
  void remove(const std::string& n) {
    std::string ln = lower(n);
    std::lock_guard<std::mutex> lk(mtx);
    names.erase(std::remove_if(names.begin(), names.end(), [&](const std::string& f) { return lower(f) == ln; }), names.end());
  }
  std::vector<std::string> snapshot() const {
    std::lock_guard<std::mutex> lk(mtx);
    return names;
  }
  void load();  // %LOCALAPPDATA%\RAIN-UI\friends.txt (plain, tiny, portable)
  void save() const;
};

extern FriendList friends; // owned by Client::init()

} // namespace rain
