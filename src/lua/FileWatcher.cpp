#include <Brute/lua/FileWatcher.hpp>

#include <system_error>

namespace Brute {

void FileWatcher::watch(const std::string& filePath) {
    filePath_ = filePath;
    lastPollTime_ = std::chrono::steady_clock::now();
    hasBaseline_ = readFileStamp(lastWriteTime_, lastFileSize_);
}

void FileWatcher::clear() {
    filePath_.clear();
    hasBaseline_ = false;
    lastFileSize_ = 0;
}

void FileWatcher::setPollInterval(std::chrono::milliseconds interval) {
    pollInterval_ = interval;
}

std::chrono::milliseconds FileWatcher::getPollInterval() const {
    return pollInterval_;
}

bool FileWatcher::pollChanged() {
    if (filePath_.empty()) {
        return false;
    }

    const auto now = std::chrono::steady_clock::now();
    if (now - lastPollTime_ < pollInterval_) {
        return false;
    }
    lastPollTime_ = now;

    std::filesystem::file_time_type currentTime{};
    std::uintmax_t currentSize = 0;
    if (!readFileStamp(currentTime, currentSize)) {
        // File may be mid-save (atomic delete+rename). Retry next poll.
        return false;
    }

    if (!hasBaseline_) {
        hasBaseline_ = true;
        lastWriteTime_ = currentTime;
        lastFileSize_ = currentSize;
        return true;
    }

    if (currentTime != lastWriteTime_ || currentSize != lastFileSize_) {
        lastWriteTime_ = currentTime;
        lastFileSize_ = currentSize;
        return true;
    }

    return false;
}

const std::string& FileWatcher::getWatchedPath() const {
    return filePath_;
}

bool FileWatcher::readFileStamp(std::filesystem::file_time_type& outTime, std::uintmax_t& outSize) const {
    std::error_code ec;
    if (!std::filesystem::exists(filePath_, ec) || ec) {
        return false;
    }

    const auto writeTime = std::filesystem::last_write_time(filePath_, ec);
    if (ec) {
        return false;
    }

    const auto fileSize = std::filesystem::file_size(filePath_, ec);
    if (ec) {
        return false;
    }

    outTime = writeTime;
    outSize = fileSize;
    return true;
}

} // namespace Brute
