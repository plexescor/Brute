#pragma once

#include <Brute/Export.hpp>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>

namespace Brute {

// Single-threaded, non-blocking polling file watcher built on std::filesystem.
// Safe against atomic-rename saves and transient missing files while editors write.
class BRUTE_API FileWatcher {
public:
    FileWatcher() = default;

    void watch(const std::string& filePath);
    void clear();

    void setPollInterval(std::chrono::milliseconds interval);
    std::chrono::milliseconds getPollInterval() const;

    // Returns true once when the watched file's modification time or size changes.
    // Updates its recorded baseline immediately so broken saves are logged once.
    bool pollChanged();

    const std::string& getWatchedPath() const;

private:
    bool readFileStamp(std::filesystem::file_time_type& outTime, std::uintmax_t& outSize) const;

    std::string filePath_;
    std::chrono::milliseconds pollInterval_{200};
    std::chrono::steady_clock::time_point lastPollTime_{};

    bool hasBaseline_ = false;
    std::filesystem::file_time_type lastWriteTime_{};
    std::uintmax_t lastFileSize_ = 0;
};

} // namespace Brute
