#include "rhf_disc.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <fstream>
#include <set>

#include "subprocess.h"

namespace rhf {

namespace fs = std::filesystem;

namespace {

constexpr std::uint32_t kWiiMagic = 0x5D1C9EA3;
constexpr std::uint32_t kGameCubeMagic = 0xC2339F3D;

std::uint32_t be32(const unsigned char* data) {
    return (std::uint32_t(data[0]) << 24) | (std::uint32_t(data[1]) << 16) | (std::uint32_t(data[2]) << 8) | std::uint32_t(data[3]);
}

bool read_at(std::ifstream& file, std::uint64_t offset, unsigned char* out, size_t size) {
    file.clear();
    file.seekg(static_cast<std::streamoff>(offset));
    file.read(reinterpret_cast<char*>(out), static_cast<std::streamsize>(size));
    return static_cast<size_t>(file.gcount()) == size;
}

bool valid_id(const unsigned char* id) {
    for (int i = 0; i < 6; i++) {
        if (!std::isupper(id[i]) && !std::isdigit(id[i])) {
            return false;
        }
    }
    return true;
}

// The first 0x60 bytes of a disc: ID at 0, title at 0x20, Wii magic at 0x18, GameCube magic at 0x1C.
bool parse_header(const unsigned char* header, DiscInfo& info) {
    bool wii = be32(header + 0x18) == kWiiMagic;
    bool gamecube = be32(header + 0x1C) == kGameCubeMagic;
    if (!valid_id(header) || (!wii && !gamecube)) {
        return false;
    }
    info.id.assign(reinterpret_cast<const char*>(header), 6);
    const char* title = reinterpret_cast<const char*>(header + 0x20);
    info.title.assign(title, strnlen(title, 0x40));
    return true;
}

std::string lowered_extension(const fs::path& path) {
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

}

bool is_disc_extension(const fs::path& path) {
    static const std::set<std::string> kExtensions = {".iso", ".rvz", ".wbfs", ".ciso", ".wia", ".gcm"};
    return kExtensions.count(lowered_extension(path)) != 0;
}

const char* region_name(const std::string& id) {
    char region = id.size() >= 4 ? id[3] : '?';
    switch (region) {
    case 'E':
        return "USA";
    case 'P':
        return "PAL";
    case 'J':
        return "Japan";
    case 'K':
        return "Korea";
    default:
        return "?";
    }
}

DiscInfo probe_disc(const fs::path& path) {
    DiscInfo info;
    info.path = path;
    std::error_code error;
    info.size = fs::file_size(path, error);
    std::ifstream file(path, std::ios::binary);
    std::array<unsigned char, 0x60> header{};
    std::array<unsigned char, 0x10> magic{};
    bool parsed = false;
    if (file && read_at(file, 0, magic.data(), magic.size())) {
        if (std::memcmp(magic.data(), "RVZ\x01", 4) == 0 || std::memcmp(magic.data(), "WIA\x01", 4) == 0) {
            // WIA and RVZ: a 0x48-byte header, then header 2 whose disc header copy starts 0x10 bytes in.
            info.format = magic[0] == 'R' ? "RVZ" : "WIA";
            parsed = read_at(file, 0x48 + 0x10, header.data(), header.size()) && parse_header(header.data(), info);
        } else if (std::memcmp(magic.data(), "WBFS", 4) == 0) {
            // WBFS: byte 8 is log2 of the sector size; the first disc's header sits at the second sector.
            info.format = "WBFS";
            std::uint64_t sector = std::uint64_t(1) << std::min<unsigned>(magic[8], 31);
            parsed = read_at(file, sector, header.data(), header.size()) && parse_header(header.data(), info);
        } else if (std::memcmp(magic.data(), "CISO", 4) == 0) {
            info.format = "CISO";
            parsed = read_at(file, 0x8000, header.data(), header.size()) && parse_header(header.data(), info);
        } else {
            info.format = lowered_extension(path) == ".gcm" ? "GCM" : "ISO";
            parsed = read_at(file, 0, header.data(), header.size()) && parse_header(header.data(), info);
        }
    }
    if (!parsed) {
        info.verdict = DiscVerdict::Unreadable;
    } else if (info.id == kSupportedId) {
        info.verdict = DiscVerdict::Supported;
    } else if (info.id.compare(0, 3, "SOM") == 0) {
        info.verdict = DiscVerdict::OtherRegion;
    } else {
        info.verdict = DiscVerdict::OtherGame;
    }
    return info;
}

DiscScanner::~DiscScanner() {
    stop_ = true;
    if (thread_.joinable()) {
        thread_.join();
    }
}

void DiscScanner::start() {
    if (thread_.joinable()) {
        stop_ = true;
        thread_.join();
    }
    stop_ = false;
    done_ = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        results_.clear();
    }
    thread_ = std::thread([this] { run(); });
}

bool DiscScanner::done() const {
    return done_;
}

std::vector<DiscInfo> DiscScanner::results() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return results_;
}

void DiscScanner::run() {
    std::vector<std::pair<fs::path, int>> roots;
#ifdef _WIN32
    fs::path home = path_from(environment_value("USERPROFILE"));
#else
    fs::path home = path_from(environment_value("HOME"));
#endif
    if (!home.empty()) {
        for (const char* name : {"Downloads", "Desktop", "Documents", "Videos"}) {
            roots.emplace_back(home / name, 2);
        }
    }
#ifdef _WIN32
    for (char drive = 'C'; drive <= 'Z'; drive++) {
        fs::path root = std::string(1, drive) + ":\\";
        std::error_code error;
        if (fs::exists(root, error)) {
            roots.emplace_back(root, 0);
        }
    }
#else
    std::string user = environment_value("USER");
    for (fs::path mounts : {fs::path("/media") / user, fs::path("/run/media") / user, fs::path("/mnt")}) {
        std::error_code error;
        for (const auto& entry : fs::directory_iterator(mounts, error)) {
            if (entry.is_directory(error)) {
                roots.emplace_back(entry.path(), 0);
            }
        }
    }
#endif
    std::set<fs::path> seen;
    for (const auto& [root, depth] : roots) {
        std::error_code error;
        auto options = fs::directory_options::skip_permission_denied;
        for (auto it = fs::recursive_directory_iterator(root, options, error); !error && it != fs::recursive_directory_iterator(); it.increment(error)) {
            if (stop_) {
                return;
            }
            if (it.depth() >= depth) {
                it.disable_recursion_pending();
            }
            std::error_code status;
            if (!it->is_regular_file(status) || !is_disc_extension(it->path())) {
                continue;
            }
            fs::path canonical = fs::weakly_canonical(it->path(), status);
            if (!seen.insert(canonical).second) {
                continue;
            }
            DiscInfo info = probe_disc(it->path());
            if (info.verdict == DiscVerdict::Unreadable) {
                continue;
            }
            std::lock_guard<std::mutex> lock(mutex_);
            results_.push_back(info);
            std::stable_sort(results_.begin(), results_.end(), [](const DiscInfo& a, const DiscInfo& b) {
                return static_cast<int>(a.verdict) < static_cast<int>(b.verdict);
            });
        }
    }
    done_ = true;
}

}
