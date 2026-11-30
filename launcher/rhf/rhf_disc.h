#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// Finds Wii disc images on the PC and reads their game ID from the file header, without any external tool.
namespace rhf {

enum class DiscVerdict { Supported, OtherRegion, OtherGame, Unreadable };

struct DiscInfo {
    std::filesystem::path path;
    std::uintmax_t size = 0;
    std::string format;
    std::string id;
    std::string title;
    DiscVerdict verdict = DiscVerdict::Unreadable;
};

constexpr const char* kSupportedId = "SOME01";

DiscInfo probe_disc(const std::filesystem::path& path);
bool is_disc_extension(const std::filesystem::path& path);
const char* region_name(const std::string& id);

// Scans Downloads, Desktop, Documents (two folder levels deep) and the top of every drive on a thread.
class DiscScanner {
public:
    ~DiscScanner();
    void start();
    bool done() const;
    std::vector<DiscInfo> results() const;

private:
    void run();

    std::thread thread_;
    std::atomic<bool> done_{false};
    std::atomic<bool> stop_{false};
    mutable std::mutex mutex_;
    std::vector<DiscInfo> results_;
};

}
