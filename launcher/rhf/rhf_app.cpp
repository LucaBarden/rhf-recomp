#include "rhf_app.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>

#include "payload.h"
#include "prefs.h"
#include "rhf_fx.h"
#include "rhf_text.h"
#include "sha256.h"
#include "shortcut.h"
#include "subprocess.h"
#include "texts.h"
#include "ui.h"
#include "updater.h"

void rhf_wake_main_loop();

namespace rhf {

namespace fs = std::filesystem;
using fx::px;

namespace {

constexpr float kTitlebar = 64.0f;
constexpr float kMargin = 56.0f;

std::string format(const char* pattern, const std::string& a, const std::string& b = "", const std::string& c = "") {
    std::string out;
    for (const char* p = pattern; *p; p++) {
        if (p[0] == '%' && (p[1] == '1' || p[1] == '2' || p[1] == '3')) {
            out += p[1] == '1' ? a : p[1] == '2' ? b : c;
            p++;
        } else {
            out += *p;
        }
    }
    return out;
}

std::string gigabytes(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), value >= 10 ? "%.0f GB" : "%.1f GB", value);
    return buffer;
}

std::string file_size(std::uintmax_t bytes) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.0f MB", bytes / (1024.0 * 1024.0));
    return buffer;
}

std::string minutes(double seconds) {
    char buffer[32];
    if (seconds < 90) {
        std::snprintf(buffer, sizeof(buffer), "%.0f s", seconds);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.0f min", std::ceil(seconds / 60.0));
    }
    return buffer;
}

std::string fit(ImFont* font, float size, const std::string& value, float width) {
    if (fx::text_size(font, size, value.c_str()).x <= width) {
        return value;
    }
    for (size_t cut = 1; cut < value.size(); cut++) {
        std::string candidate = "..." + value.substr(cut);
        if (fx::text_size(font, size, candidate.c_str()).x <= width) {
            return candidate;
        }
    }
    return "...";
}

int compile_jobs() {
    int cores = std::max(1, SDL_GetNumLogicalCPUCores());
    int memory = SDL_GetSystemRAM();
    int by_memory = memory > 0 ? (memory - 1536) / 640 : cores;
    return std::clamp(by_memory, 1, cores);
}

std::string read_disc_id(const fs::path& extracted) {
    std::ifstream file(extracted / "sys" / "boot.bin", std::ios::binary);
    char id[6] = {};
    file.read(id, sizeof(id));
    return file ? std::string(id, sizeof(id)) : std::string();
}

std::set<std::string> supported_dol_hashes(const fs::path& root) {
    std::set<std::string> hashes;
    std::ifstream file(root / "games" / kGame / "game.toml", std::ios::binary);
    const std::string prefix = "[versions.";
    for (std::string line; std::getline(file, line);) {
        if (line.compare(0, prefix.size(), prefix) == 0 && line.size() >= prefix.size() + 64) {
            hashes.insert(line.substr(prefix.size(), 64));
        }
    }
    return hashes;
}

ImU32 verdict_color(DiscVerdict verdict) {
    switch (verdict) {
    case DiscVerdict::Supported:
        return fx::kMint;
    case DiscVerdict::OtherRegion:
        return fx::kOrange;
    default:
        return fx::kRed;
    }
}

std::string verdict_text(const DiscInfo& disc) {
    const Strings& s = tr();
    switch (disc.verdict) {
    case DiscVerdict::Supported:
        return s.disc_ok;
    case DiscVerdict::OtherRegion:
        return format(s.disc_region, region_name(disc.id), disc.id);
    case DiscVerdict::OtherGame:
        return format(s.disc_other, disc.id + (disc.title.empty() ? "" : ", " + disc.title));
    default:
        return s.disc_unreadable;
    }
}

bool toggle(const char* id, ImVec2 pos, bool value) {
    ImVec2 size(px(56), px(30));
    ImGui::SetCursorScreenPos(pos);
    bool clicked = ImGui::InvisibleButton(id, size);
    if (ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    if (clicked) {
        value = !value;
    }
    float on = ui::animate(ImHashStr(id), value ? 1.0f : 0.0f, 20.0f);
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddRectFilled(pos + ImVec2(0, px(3)), pos + size + ImVec2(0, px(3)), fx::kInk, size.y * 0.5f);
    list->AddRectFilled(pos, pos + size, fx::lerp(IM_COL32(86, 60, 118, 255), fx::kMint, on), size.y * 0.5f);
    list->AddRect(pos, pos + size, fx::kInk, size.y * 0.5f, px(2.2f));
    ImVec2 knob(pos.x + size.y * 0.5f + (size.x - size.y) * on, pos.y + size.y * 0.5f);
    list->AddCircleFilled(knob, size.y * 0.36f, fx::kCream, 24);
    list->AddCircle(knob, size.y * 0.36f, fx::kInk, 24, px(2));
    return value;
}

int segmented(const char* id, ImVec2 pos, const std::vector<std::string>& labels, int active) {
    ImDrawList* list = ImGui::GetWindowDrawList();
    float height = px(36);
    float width = 0.0f;
    std::vector<float> widths;
    for (const std::string& label : labels) {
        widths.push_back(fx::text_size(fx::extrabold(), px(14), label.c_str()).x + px(32));
        width += widths.back();
    }
    list->AddRectFilled(pos + ImVec2(0, px(3)), pos + ImVec2(width, height + px(3)), fx::kInk, height * 0.5f);
    list->AddRectFilled(pos, pos + ImVec2(width, height), IM_COL32(52, 30, 78, 255), height * 0.5f);
    float x = pos.x;
    float target = 0.0f;
    for (int i = 0; i < active; i++) {
        target += widths[i];
    }
    float slide = ui::animate(ImHashStr(id), target, 18.0f);
    list->AddRectFilled(ImVec2(pos.x + slide + px(3), pos.y + px(3)), ImVec2(pos.x + slide + widths[active] - px(3), pos.y + height - px(3)), fx::kYellow, height * 0.5f);
    list->AddRect(ImVec2(pos.x + slide + px(3), pos.y + px(3)), ImVec2(pos.x + slide + widths[active] - px(3), pos.y + height - px(3)), fx::kInk, height * 0.5f, px(2));
    int result = active;
    for (size_t i = 0; i < labels.size(); i++) {
        ImGui::SetCursorScreenPos(ImVec2(x, pos.y));
        ImGui::PushID(id);
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::InvisibleButton("##segment", ImVec2(widths[i], height))) {
            result = static_cast<int>(i);
        }
        if (ImGui::IsItemHovered()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        ImGui::PopID();
        ImGui::PopID();
        ImVec2 size = fx::text_size(fx::extrabold(), px(14), labels[i].c_str());
        fx::text(list, fx::extrabold(), px(14), ImVec2(x + (widths[i] - size.x) * 0.5f, pos.y + (height - size.y) * 0.5f),
                 static_cast<int>(i) == active ? fx::kInk : fx::kMuted, labels[i].c_str());
        x += widths[i];
    }
    list->AddRect(pos, pos + ImVec2(width, height), fx::kInk, height * 0.5f, px(2.2f));
    return result;
}

float centered_x(const ImRect& area, float width) {
    return std::round(area.Min.x + (area.GetWidth() - width) * 0.5f);
}

void centered_text(ImDrawList* list, const ImRect& area, float y, ImFont* font, float size, ImU32 color, const char* value, float wrap = 0.0f) {
    if (wrap <= 0.0f) {
        ImVec2 extent = fx::text_size(font, size, value);
        fx::text(list, font, size, ImVec2(centered_x(area, extent.x), y), color, value);
        return;
    }
    // Wrapped text, each line centered.
    std::string text(value);
    size_t start = 0;
    while (start < text.size()) {
        size_t end = start;
        size_t last_space = std::string::npos;
        while (end < text.size()) {
            if (text[end] == ' ') {
                if (fx::text_size(font, size, text.substr(start, end - start).c_str()).x > wrap && last_space != std::string::npos) {
                    break;
                }
                last_space = end;
            }
            end++;
        }
        if (end < text.size() || fx::text_size(font, size, text.substr(start).c_str()).x > wrap) {
            end = last_space != std::string::npos ? last_space : end;
        }
        std::string line = text.substr(start, end - start);
        ImVec2 extent = fx::text_size(font, size, line.c_str());
        fx::text(list, font, size, ImVec2(centered_x(area, extent.x), y), color, line.c_str());
        y += size * 1.35f;
        start = end + 1;
    }
}

}

App::App(SDL_Window* window, Project project)
    : window_(window), project_(std::move(project)), toolchain_(project_.root / "build" / "deps" / "toolchain", launcher_path().parent_path() / "tools") {
    std::string language = pref("language");
    if (language.empty()) {
        int count = 0;
        SDL_Locale** locales = SDL_GetPreferredLocales(&count);
        if (locales && count > 0 && locales[0]->language && std::string(locales[0]->language) == "de") {
            language = "de";
        }
        SDL_free(locales);
    }
    set_language(language == "de" ? Language::German : Language::English);
    shortcut_ = pref("shortcut") != "0";
    screen_ = Screen::Home;
    use_root(project_.root);
}

void App::use_root(const fs::path& root) {
    // Bundled tools (next to the launcher) and downloaded ones (in the install folder) go first on PATH, so the
    // checks and every build step find them.
    project_.root = root;
    toolchain_ = Toolchain(root / "build" / "deps" / "toolchain", launcher_path().parent_path() / "tools");
    toolchain_.add_to_path();
    // The recompiler scripts pick their game from WP_GAME.
    set_environment("WP_GAME", kGame);
    refresh_install_state();
    refresh_disk(0.0f, true);
}

void App::refresh_install_state() {
    if (install_check_.valid()) {
        install_check_.wait();
    }
    installed_ = pref("installed") == utf8_of(project_.root);
    Project project = project_;
    install_check_ = std::async(std::launch::async, [project] {
        std::error_code error;
        return fs::exists(project.executable(), error) && project.translation_current();
    });
}

void App::poll_install_state() {
    if (install_check_.valid() && install_check_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        installed_ = install_check_.get();
        set_pref("installed", installed_ ? utf8_of(project_.root) : std::string());
    }
}

void App::refresh_disk(float delta, bool force) {
    disk_timer_ -= delta;
    if (!force && disk_timer_ > 0.0f) {
        return;
    }
    disk_timer_ = 2.0f;
    free_gigabytes_ = project_.free_gigabytes();
    needed_gigabytes_ = project_.needed_gigabytes();
}

bool App::built() const {
    if (demo_view_ || demo_built_) {
        return demo_built_;
    }
    return installed_;
}

bool App::quit() const {
    return quit_;
}

void App::request_quit() {
    if (runner_.running()) {
        runner_.cancel();
    }
    quit_ = true;
}

void App::go(Screen screen) {
    if (screen == Screen::Files && screen_ != Screen::Files) {
        scanner_.start();
        refresh_disk(0.0f, true);
    }
    screen_ = screen;
    screen_time_ = 0.0f;
    transition_ = 0.0f;
}

void App::select_disc(const fs::path& path) {
    DiscInfo info = probe_disc(path);
    auto same = [&](const DiscInfo& other) { return other.path == info.path; };
    extra_discs_.erase(std::remove_if(extra_discs_.begin(), extra_discs_.end(), same), extra_discs_.end());
    extra_discs_.insert(extra_discs_.begin(), info);
    if (info.verdict == DiscVerdict::Supported) {
        selected_ = info;
    }
    if (screen_ != Screen::Files && screen_ != Screen::Build) {
        go(Screen::Files);
    }
}

bool App::consume(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_DROP_BEGIN:
        dragging_ = true;
        return true;
    case SDL_EVENT_DROP_COMPLETE:
        dragging_ = false;
        return true;
    case SDL_EVENT_DROP_FILE:
        dragging_ = false;
        if (event.drop.data && screen_ != Screen::Build) {
            select_disc(path_from(event.drop.data));
        }
        return true;
    default:
        return false;
    }
}

void App::browse_disc() {
    static const SDL_DialogFileFilter kFilters[] = {{"Wii disc image", "iso;rvz;wbfs;ciso;wia;gcm"}, {"All files", "*"}};
    SDL_ShowOpenFileDialog(
        [](void* data, const char* const* files, int) {
            App* app = static_cast<App*>(data);
            if (files && files[0]) {
                std::lock_guard<std::mutex> lock(app->dialog_mutex_);
                app->dialog_disc_ = files[0];
            }
            rhf_wake_main_loop();
        },
        this, window_, kFilters, 2, nullptr, false);
}

void App::browse_folder() {
    SDL_ShowOpenFolderDialog(
        [](void* data, const char* const* files, int) {
            App* app = static_cast<App*>(data);
            if (files && files[0]) {
                std::lock_guard<std::mutex> lock(app->dialog_mutex_);
                app->dialog_folder_ = files[0];
            }
            rhf_wake_main_loop();
        },
        this, window_, utf8_of(project_.root.parent_path()).c_str(), false);
}

void App::take_dialog_results() {
    std::string disc;
    std::string folder;
    {
        std::lock_guard<std::mutex> lock(dialog_mutex_);
        disc.swap(dialog_disc_);
        folder.swap(dialog_folder_);
    }
    if (!disc.empty()) {
        select_disc(path_from(disc));
    }
    if (!folder.empty() && project_.packaged) {
        use_root(path_from(folder) / kInstallFolderName);
        set_pref("root", utf8_of(project_.root));
    }
}

void App::open_folder(const fs::path& path) {
    std::error_code error;
    fs::create_directories(path, error);
#ifdef _WIN32
    std::string url = "file:///" + utf8_of(fs::absolute(path, error));
    std::replace(url.begin(), url.end(), '\\', '/');
#else
    std::string url = "file://" + utf8_of(fs::absolute(path, error));
#endif
    SDL_OpenURL(url.c_str());
}

void App::start_build() {
    const Strings& s = tr();
    if (runner_.running() || !selected_) {
        return;
    }
    log_.clear();
    message_.clear();
    outcome_ = Outcome::None;
    show_log_ = false;
    std::error_code error;
    fs::create_directories(project_.root, error);
    if (shortcut_ && project_.packaged) {
        std::string failure;
        create_desktop_shortcut(launcher_path(), launcher_path().parent_path(), launcher_path(), "Rhythm Heaven Fever Recomp", failure);
    }
    set_pref("shortcut", shortcut_ ? "1" : "0");
    std::vector<ToolStatus> tools = toolchain_.inspect();
    for (const ToolStatus& tool : tools) {
        log_.push_back(tool.program + ": " + (tool.usable ? tool.version : std::string("download")));
    }
    int jobs = compile_jobs();
    std::vector<Step> steps;
    if (project_.packaged) {
        Step prepare;
        prepare.title = s.st_prepare;
        fs::path root = project_.root;
        prepare.action = [root](std::string& message) { return extract_payload(root, message); };
        steps.push_back(prepare);
    }
    for (Step& step : toolchain_.preparation(tools, false)) {
        steps.push_back(std::move(step));
    }
    std::string python = toolchain_.python();
    Project project = project_;
    auto program = [&](const char* title, std::string name, std::vector<std::string> arguments, float weight) {
        Step step;
        step.title = title;
        step.program = std::move(name);
        step.arguments = std::move(arguments);
        step.weight = weight;
        steps.push_back(step);
    };
    std::string disc = utf8_of(selected_->path);
    std::string extracted = std::string("games/") + kGame + "/extracted";
    Step verify;
    verify.title = s.st_verify;
    verify.weight = 2.0f;
    verify.skip = [project] { return project.extracted(); };
    verify.action = [disc](std::string& message) {
        std::string output = capture("nodtool", {"--no-color", "verify", disc});
        if (output.find("\xE2\x9D\x8C") != std::string::npos) {
            message = texts().disc_damaged;
            return false;
        }
        size_t found = output.find("Redump: ");
        message = found == std::string::npos ? texts().disc_unknown : output.substr(found, output.find_first_of("\r\n", found) - found);
        return true;
    };
    steps.push_back(verify);
    program(s.st_extract, "nodtool", {"extract", disc, extracted}, 2.0f);
    steps.back().skip = [project] { return project.extracted(); };
    Step supported;
    supported.title = s.st_check;
    supported.action = [project](std::string& message) {
        fs::path folder = project.extracted_folder();
        std::set<std::string> hashes = supported_dol_hashes(project.root);
        if (read_disc_id(folder) != kSupportedId) {
            message = format(tr().disc_other, read_disc_id(folder));
            return false;
        }
        if (!hashes.empty() && hashes.count(sha256_of(folder / "sys" / "main.dol")) == 0) {
            message = texts().disc_unsupported;
            return false;
        }
        return true;
    };
    steps.push_back(supported);
    std::vector<std::string> sdl_arguments = {"tools/fetch_sdl.py"};
    fs::path sdl_archive = launcher_path().parent_path() / "tools" / "sdl3" / "SDL3-devel-3.4.16-mingw.tar.gz";
    if (fs::exists(sdl_archive, error)) {
        sdl_arguments.push_back("--archive");
        sdl_arguments.push_back(utf8_of(sdl_archive));
    }
    program(s.st_sdl, python, sdl_arguments, 1.0f);
    program(s.st_translate, python, {"recompiler/recomp.py"}, 2.0f);
    program(s.st_dsp, python, {"recompiler/dsp/recomp_dsp.py"}, 1.0f);
    auto translated = std::make_shared<int>(-1);
    for (size_t i = steps.size() - 2; i < steps.size(); i++) {
        steps[i].skip = [project, translated] {
            if (*translated < 0) {
                *translated = project.translation_current() ? 1 : 0;
            }
            return *translated == 1;
        };
    }
    std::vector<std::string> configure = {"-S", ".", "-B", "build/out", "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", std::string("-DWP_GAME=") + kGame};
#ifndef _WIN32
    // On Linux the game needs SDL3 for its window, audio and input.
    configure.push_back("-DWP_REQUIRE_SDL3=ON");
    configure.push_back("-DWP_FETCH_SDL3=ON");
#endif
    program(s.st_configure, "cmake", configure, 1.0f);
    program(s.st_compile, "cmake", {"--build", "build/out", "--parallel", std::to_string(jobs), "--target", kGame}, 24.0f);
    runner_.start(std::move(steps), project_.root, [] { rhf_wake_main_loop(); });
    was_running_ = true;
    go(Screen::Build);
}

void App::finish_build() {
    RunnerView view = runner_.view();
    outcome_ = view.outcome;
    runner_.take_output(log_);
    if (outcome_ == Outcome::Success) {
        project_.store_translation_stamp();
        if (project_.packaged) {
            std::string failure;
            project_.install_game(failure);
        }
        refresh_install_state();
        go(Screen::Done);
    } else {
        show_log_ = outcome_ == Outcome::Failure;
        message_ = outcome_ == Outcome::Cancelled ? tr().build_cancelled : "";
    }
    if (cli_) {
        std::error_code error;
        fs::create_directories(project_.root / "build", error);
        std::ofstream file(project_.root / "build" / "install.log", std::ios::binary | std::ios::trunc);
        for (const std::string& line : log_) {
            file << line << '\n';
        }
        exit_code_ = outcome_ == Outcome::Success ? 0 : 1;
        quit_ = true;
    }
}

void App::play() {
    std::error_code error;
    fs::create_directories(project_.root / "logs", error);
    SDL_setenv_unsafe("WP_LOG_FILE", utf8_of(fs::absolute(project_.root / "logs" / "game.log", error)).c_str(), 1);
#ifndef _WIN32
    fs::permissions(project_.executable(), fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, error);
#endif
    if (!start_detached(utf8_of(project_.executable()), project_.root)) {
        message_ = tr().start_failed;
        return;
    }
    message_ = tr().playing;
    fx::confetti_burst(ImGui::GetIO().DisplaySize * ImVec2(0.5f, 0.78f), 60, 2.2f);
}

bool App::cli_install(const fs::path& disc) {
    cli_ = true;
    select_disc(disc);
    if (!selected_) {
        std::fprintf(stderr, "%s is not a supported disc image\n", utf8_of(disc).c_str());
        exit_code_ = 2;
        quit_ = true;
        return false;
    }
    start_build();
    return true;
}

int App::exit_code() const {
    return exit_code_;
}

std::string App::shown_root() const {
    return demo_active_ ? std::string("C:\\Users\\you\\AppData\\Local\\RhythmHeavenFeverRecomp") : utf8_of(project_.root);
}

void App::demo(int page) {
    demo_active_ = true;
    free_gigabytes_ = 412.0;
    needed_gigabytes_ = 5.0;
    disk_timer_ = 1e9f;
    demo_view_.reset();
    demo_built_ = false;
    demo_settings_ = false;
    settings_open_ = false;
    outcome_ = Outcome::None;
    show_log_ = false;
    RunnerView view;
    const Strings& s = tr();
    view.titles = {s.st_prepare, "Download nodtool", "Download Ninja", "Download MinGW-w64 GCC", s.st_verify, s.st_extract, s.st_check, s.st_sdl, s.st_translate,
                   s.st_dsp, s.st_configure, s.st_compile};
    view.states.assign(view.titles.size(), StepState::Waiting);
    DiscInfo good;
    good.path = path_from("C:/Users/you/Downloads/Rhythm Heaven Fever (USA).rvz");
    good.size = 595475228;
    good.format = "RVZ";
    good.id = "SOME01";
    good.title = "RHYTHM HEAVEN FEVER";
    good.verdict = DiscVerdict::Supported;
    DiscInfo pal = good;
    pal.path = path_from("D:/Wii/Rhythm Paradise (Europe).wbfs");
    pal.id = "SOMP01";
    pal.format = "WBFS";
    pal.verdict = DiscVerdict::OtherRegion;
    DiscInfo other = good;
    other.path = path_from("C:/Users/you/Desktop/Some Other Game.iso");
    other.id = "RABC01";
    other.title = "SOME OTHER GAME";
    other.format = "ISO";
    other.size = 4699979776ull;
    other.verdict = DiscVerdict::OtherGame;
    switch (page) {
    case 0:
        screen_ = Screen::Home;
        break;
    case 1:
        screen_ = Screen::Files;
        extra_discs_ = {good, pal, other};
        selected_.reset();
        break;
    case 2:
        screen_ = Screen::Files;
        extra_discs_ = {good, pal, other};
        selected_ = good;
        break;
    case 3:
        screen_ = Screen::Setup;
        selected_ = good;
        break;
    case 4:
        screen_ = Screen::Build;
        for (int i = 0; i < 8; i++) {
            view.states[i] = i == 1 || i == 2 ? StepState::Skipped : StepState::Done;
        }
        view.states[8] = StepState::Running;
        view.current = 8;
        view.progress = 0.58f;
        view.remaining_seconds = 6 * 60;
        demo_view_ = view;
        log_ = {"> python recompiler/recomp.py", "functions 8140, instructions 505343, files 24", "illegal words 14, jump tables 157, unresolved indirect jumps 219"};
        show_log_ = true;
        break;
    case 5:
        screen_ = Screen::Build;
        for (int i = 0; i < 11; i++) {
            view.states[i] = StepState::Done;
        }
        view.states[11] = StepState::Failed;
        view.current = 11;
        view.progress = 0.8f;
        view.outcome = Outcome::Failure;
        demo_view_ = view;
        outcome_ = Outcome::Failure;
        log_ = {"> cmake --build build/out --target rhf", "FAILED: example error to show the failure screen", "ninja: build stopped: subcommand failed."};
        show_log_ = true;
        break;
    case 6:
        screen_ = Screen::Done;
        demo_built_ = true;
        fx::confetti_burst(ImGui::GetIO().DisplaySize * ImVec2(0.25f, 1.0f), 90, 1.4f);
        fx::confetti_burst(ImGui::GetIO().DisplaySize * ImVec2(0.75f, 1.0f), 90, 1.4f);
        break;
    case 7:
        screen_ = Screen::Home;
        demo_built_ = true;
        break;
    case 8:
        screen_ = Screen::Home;
        demo_built_ = true;
        demo_settings_ = true;
        settings_open_ = true;
        break;
    default:
        break;
    }
    screen_time_ = 2.0f;
    transition_ = 1.0f;
}

void App::banner(float delta) {
    fx::tick(delta);
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 size = io.DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("banner", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings);
    ImRect whole(ImVec2(0, 0), size);
    ImVec2 mascot_base(size.x * 0.75f, size.y * 0.8f);
    fx::background(ImGui::GetBackgroundDrawList(), whole, ImVec2(size.x * 0.75f, size.y * 0.55f), 1.0f);
    ImDrawList* list = ImGui::GetWindowDrawList();
    float logo_size = size.y * 0.24f;
    ImVec2 logo_center(size.x * 0.33f, size.y * 0.47f);
    fx::logo(list, logo_center, logo_size);
    const char* tagline = "Your own disc. A native PC game. No emulator.";
    ImVec2 tag = fx::text_size(fx::extrabold(), size.y * 0.058f, tagline);
    ImVec2 tag_min(logo_center.x - tag.x * 0.5f - px(18), size.y * 0.72f);
    list->AddRectFilled(tag_min, tag_min + tag + ImVec2(px(36), px(16)), fx::alpha(fx::kInk, 0.6f), px(20));
    list->AddRect(tag_min, tag_min + tag + ImVec2(px(36), px(16)), fx::alpha(fx::kYellow, 0.5f), px(20), px(2));
    fx::text(list, fx::extrabold(), size.y * 0.058f, tag_min + ImVec2(px(18), px(8)), fx::kCream, tagline);
    fx::rings(list, mascot_base - ImVec2(0, size.y * 0.2f), size.y * 0.25f, fx::kYellow);
    fx::mascot(list, mascot_base, size.y * 0.42f, 1.0f);
    ImGui::End();
}

void App::frame(float delta) {
    fx::tick(delta);
    ui::request_frames(2);
    screen_time_ += delta;
    transition_ = std::min(1.0f, transition_ + delta * 4.0f);
    take_dialog_results();
    poll_install_state();
    refresh_disk(delta, false);
    if (was_running_ && !runner_.running()) {
        was_running_ = false;
        finish_build();
    }
    if (runner_.running()) {
        runner_.take_output(log_);
        if (log_.size() > 4000) {
            log_.erase(log_.begin(), log_.begin() + static_cast<long>(log_.size() - 4000));
        }
    }

    ImGuiIO& io = ImGui::GetIO();
    ImVec2 size = io.DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("rhf", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImRect whole(ImVec2(0, 0), size);
    ImVec2 focus = screen_ == Screen::Home || screen_ == Screen::Done ? ImVec2(size.x * 0.5f, size.y * 0.42f) : ImVec2(size.x * 0.82f, size.y * 0.2f);
    float energy = screen_ == Screen::Done ? 1.0f : screen_ == Screen::Build ? 0.8f : 0.55f;
    ImVec2 shown_focus(ui::animate(ImHashStr("focus-x"), focus.x, 5.0f), ui::animate(ImHashStr("focus-y"), focus.y, 5.0f));
    fx::background(ImGui::GetBackgroundDrawList(), whole, shown_focus, energy);

    ImRect area(ImVec2(0, px(kTitlebar)), size);
    float slide = (1.0f - ui::ease_out(transition_)) * px(40);
    ImRect moved(area.Min + ImVec2(slide, 0), area.Max + ImVec2(slide, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.25f + 0.75f * ui::ease_out(transition_));
    if (!settings_open_) {
        switch (screen_) {
        case Screen::Home:
            home(moved);
            break;
        case Screen::Files:
            files(moved);
            break;
        case Screen::Setup:
            setup(moved);
            break;
        case Screen::Build:
            build(moved);
            break;
        case Screen::Done:
            done(moved);
            break;
        }
    } else {
        ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.0f);
        ImGui::BeginDisabled(true);
        home(moved);
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
    }
    ImGui::PopStyleVar();
    titlebar(size.x);
    if (settings_open_) {
        settings_overlay(whole);
    }
    if (dragging_) {
        drop_overlay(whole);
    }
    fx::confetti_draw(ImGui::GetForegroundDrawList(), delta);
    ImGui::End();
}

void App::titlebar(float width) {
    ImDrawList* list = ImGui::GetWindowDrawList();
    float height = px(kTitlebar);
    list->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(width, height), fx::alpha(fx::kInk, 0.55f), fx::alpha(fx::kInk, 0.55f), fx::alpha(fx::kInk, 0.0f),
                                  fx::alpha(fx::kInk, 0.0f));
    fx::mascot(list, ImVec2(px(36), px(48)), px(28), 0.35f);
    fx::text(list, fx::black(), px(16), ImVec2(px(62), px(16)), fx::kCream, "Rhythm Heaven Fever");
    ImVec2 name = fx::text_size(fx::black(), px(16), "Rhythm Heaven Fever");
    ImVec2 tag_min(px(62) + name.x + px(8), px(17));
    ImVec2 tag_size = fx::text_size(fx::black(), px(10.5f), "RECOMP");
    list->AddRectFilled(tag_min, tag_min + tag_size + ImVec2(px(12), px(6)), fx::kPink, px(8));
    list->AddRect(tag_min, tag_min + tag_size + ImVec2(px(12), px(6)), fx::kInk, px(8), px(1.5f));
    fx::text(list, fx::black(), px(10.5f), tag_min + ImVec2(px(6), px(3)), fx::kCream, "RECOMP");
    fx::text(list, fx::semibold(), px(11.5f), ImVec2(px(62), px(38)), fx::kDim, tr().tagline);

    // Step pills while the wizard runs.
    if (screen_ == Screen::Files || screen_ == Screen::Setup || screen_ == Screen::Build) {
        const char* names[] = {tr().step_files, tr().step_setup, tr().step_build};
        int active = screen_ == Screen::Files ? 0 : screen_ == Screen::Setup ? 1 : 2;
        float pill_height = px(38);
        std::vector<float> widths;
        float total = px(8);
        for (const char* name_text : names) {
            widths.push_back(px(38) + fx::text_size(fx::extrabold(), px(13.5f), name_text).x + px(16));
            total += widths.back();
        }
        ImVec2 origin(std::round((width - total) * 0.5f), std::round((height - pill_height) * 0.5f));
        list->AddRectFilled(origin + ImVec2(0, px(3)), origin + ImVec2(total, pill_height + px(3)), fx::kInk, pill_height * 0.5f);
        list->AddRectFilled(origin, origin + ImVec2(total, pill_height), IM_COL32(44, 24, 66, 255), pill_height * 0.5f);
        list->AddRect(origin, origin + ImVec2(total, pill_height), fx::kInk, pill_height * 0.5f, px(2));
        float x = origin.x + px(4);
        float target = 0.0f;
        for (int i = 0; i < active; i++) {
            target += widths[i];
        }
        float slide = ui::animate(ImHashStr("pill-slide"), target, 14.0f);
        ImVec2 hi_min(origin.x + px(4) + slide, origin.y + px(4));
        list->AddRectFilled(hi_min, hi_min + ImVec2(widths[active], pill_height - px(8)), fx::alpha(fx::kYellow, 0.18f), pill_height * 0.5f);
        for (int i = 0; i < 3; i++) {
            ImVec2 bubble(x + px(19), origin.y + pill_height * 0.5f);
            bool done = i < active;
            bool now = i == active;
            float radius = px(11) * (now ? 1.0f + 0.12f * fx::beat_pulse() : 1.0f);
            list->AddCircleFilled(bubble, radius + px(2), fx::kInk, 20);
            list->AddCircleFilled(bubble, radius, done ? fx::kMint : now ? fx::kYellow : IM_COL32(86, 60, 118, 255), 20);
            if (done) {
                fx::check(list, bubble, radius * 1.1f, fx::kInk, px(2.2f));
            } else {
                char digit[2] = {static_cast<char>('1' + i), 0};
                ImVec2 extent = fx::text_size(fx::black(), px(12), digit);
                fx::text(list, fx::black(), px(12), bubble - extent * 0.5f, now ? fx::kInk : fx::kMuted, digit);
            }
            ImVec2 label = fx::text_size(fx::extrabold(), px(13.5f), names[i]);
            fx::text(list, fx::extrabold(), px(13.5f), ImVec2(x + px(38), origin.y + (pill_height - label.y) * 0.5f), now ? fx::kCream : fx::kMuted, names[i]);
            x += widths[i];
        }
    }

    float radius = px(17);
    float right = width - px(30);
    if (fx::round_icon_button("close", ImVec2(right, height * 0.5f), radius, fx::kIconClose, fx::kRed)) {
        request_quit();
    }
    if (fx::round_icon_button("minimize", ImVec2(right - px(44), height * 0.5f), radius, fx::kIconMinimize, fx::kCream)) {
        SDL_MinimizeWindow(window_);
    }
    if (screen_ == Screen::Home && fx::round_icon_button("gear", ImVec2(right - px(88), height * 0.5f), radius, fx::kIconGear, fx::kYellow)) {
        settings_open_ = !settings_open_;
    }
}

void App::home(const ImRect& area) {
    const Strings& s = tr();
    ImDrawList* list = ImGui::GetWindowDrawList();
    bool ready = built();
    float h = area.GetHeight();
    float top = area.Min.y;
    float cx = area.GetCenter().x;
    float logo_size = std::min(px(64), h * 0.1f);
    fx::logo(list, ImVec2(cx - logo_size * 0.15f, top + h * 0.16f), logo_size);
    ImVec2 mascot_base(cx, top + h * 0.47f);
    fx::rings(list, mascot_base - ImVec2(0, px(48)), px(66), ready ? fx::kMint : fx::kYellow);
    fx::mascot(list, mascot_base, std::min(px(104), h * 0.17f), 1.0f);

    float y = top + h * 0.53f;
    centered_text(list, area, y, fx::black(), px(30), fx::kCream, ready ? s.ready_title : s.home_title);
    y += px(44);
    centered_text(list, area, y, fx::regular(), px(15.5f), fx::kMuted, ready ? s.ready_body : s.home_body, std::min(px(600), area.GetWidth() - px(80)));
    y += ready ? px(40) : px(62);
    if (ready) {
        std::string chip = std::string("SOME01  ·  USA  ·  ") + s.tagline;
        ImVec2 extent = fx::text_size(fx::extrabold(), px(12.5f), chip.c_str());
        ImVec2 min(centered_x(area, extent.x + px(28)), y - px(6));
        list->AddRectFilled(min, min + ImVec2(extent.x + px(28), extent.y + px(12)), fx::alpha(fx::kMint, 0.15f), px(20));
        list->AddRect(min, min + ImVec2(extent.x + px(28), extent.y + px(12)), fx::alpha(fx::kMint, 0.6f), px(20), px(1.5f));
        fx::text(list, fx::extrabold(), px(12.5f), min + ImVec2(px(14), px(6)), fx::kMint, chip.c_str());
        y += px(40);
        ImRect play_rect(ImVec2(centered_x(area, px(300)), y), ImVec2(centered_x(area, px(300)) + px(300), y + px(76)));
        if (fx::chunky_button("play", play_rect, s.play, fx::kYellow, fx::kInk, true, px(32), true)) {
            play();
        }
        y += px(98);
        float button_width = px(150);
        float gap = px(12);
        float row = button_width * 3 + gap * 2;
        float x = centered_x(area, row);
        if (fx::ghost_button("saves", ImRect(ImVec2(x, y), ImVec2(x + button_width, y + px(36))), s.saves, px(13.5f))) {
            open_folder(project_.nand_folder() / "title" / "00010000" / "534f4d45" / "data");
        }
        x += button_width + gap;
        if (fx::ghost_button("folder", ImRect(ImVec2(x, y), ImVec2(x + button_width, y + px(36))), s.folder, px(13.5f))) {
            open_folder(project_.root);
        }
        x += button_width + gap;
        if (fx::ghost_button("rebuild", ImRect(ImVec2(x, y), ImVec2(x + button_width, y + px(36))), s.rebuild, px(13.5f))) {
            go(Screen::Files);
        }
        if (!message_.empty()) {
            centered_text(list, area, y + px(50), fx::extrabold(), px(14), fx::kYellow, message_.c_str());
        }
    } else {
        ImRect cta(ImVec2(centered_x(area, px(280)), y), ImVec2(centered_x(area, px(280)) + px(280), y + px(66)));
        if (fx::chunky_button("start", cta, s.home_button, fx::kYellow, fx::kInk, true, px(26), true)) {
            go(Screen::Files);
        }
        y += px(92);
        centered_text(list, area, y, fx::semibold(), px(12.5f), fx::kDim, s.home_need, std::min(px(560), area.GetWidth() - px(80)));
    }
    if (!ready) {
        ImVec2 legal = fx::text_size(fx::semibold(), px(11), s.legal);
        ImVec2 legal_min(centered_x(area, legal.x + px(24)), area.Max.y - px(78));
        list->AddRectFilled(legal_min, legal_min + legal + ImVec2(px(24), px(10)), fx::alpha(fx::kInk, 0.5f), px(12));
        fx::text(list, fx::semibold(), px(11), legal_min + ImVec2(px(12), px(5)), fx::alpha(fx::kMuted, 0.85f), s.legal);
    }
}

void App::footer(const ImRect& area, const char* hint, const char* back, const char* next, bool next_enabled, bool next_pulse, bool& back_clicked,
                 bool& next_clicked) {
    ImDrawList* list = ImGui::GetWindowDrawList();
    float y = area.Max.y - px(84);
    if (hint) {
        fx::text(list, fx::semibold(), px(13), ImVec2(area.Min.x + px(kMargin), y + px(20)), fx::kDim, hint);
    }
    float next_width = next ? std::max(px(150), fx::text_size(fx::black(), px(18), next).x + px(56)) : 0.0f;
    float right = area.Max.x - px(kMargin);
    if (next) {
        next_clicked = fx::chunky_button("next", ImRect(ImVec2(right - next_width, y + px(4)), ImVec2(right, y + px(56))), next, next_pulse ? fx::kPink : fx::kYellow,
                                         next_pulse ? fx::kCream : fx::kInk, next_enabled, px(18), next_pulse && next_enabled);
        right -= next_width + px(16);
    }
    if (back) {
        back_clicked = fx::ghost_button("back", ImRect(ImVec2(right - px(120), y + px(12)), ImVec2(right, y + px(50))), back, px(14));
    }
}

void App::files(const ImRect& area) {
    const Strings& s = tr();
    ImDrawList* list = ImGui::GetWindowDrawList();
    float left = area.Min.x + px(kMargin);
    float right = area.Max.x - px(kMargin);
    float width = right - left;
    float y = area.Min.y + px(22);
    fx::text_outlined(list, fx::black(), px(32), ImVec2(left, y), s.files_title, fx::kCream, fx::kYellow, fx::kInk, px(3), px(3));
    y += px(46);
    fx::text(list, fx::regular(), px(15), ImVec2(left, y), fx::kMuted, s.files_body);
    y += px(36);

    // Two status cards side by side: the PC and the build tools.
    float card_width = (width - px(16)) * 0.5f;
    ImRect pc(ImVec2(left, y), ImVec2(left + card_width, y + px(82)));
    ImRect tools(ImVec2(left + card_width + px(16), y), ImVec2(right, y + px(82)));
    double free = free_gigabytes_;
    bool space_ok = free < 0 || free >= needed_gigabytes_;
    fx::panel(list, pc, fx::kPanel, px(18), space_ok ? fx::kMint : fx::kRed);
    list->AddCircleFilled(ImVec2(pc.Min.x + px(30), pc.Min.y + px(24)), px(5) * (1.0f + 0.25f * fx::beat_pulse()), space_ok ? fx::kMint : fx::kRed, 16);
    fx::text(list, fx::extrabold(), px(15), ImVec2(pc.Min.x + px(44), pc.Min.y + px(14)), fx::kCream, s.check_title);
    std::string ram = demo_active_ ? std::string("16") : std::to_string((SDL_GetSystemRAM() + 512) / 1024);
    std::string threads = demo_active_ ? std::string("12") : std::to_string(SDL_GetNumLogicalCPUCores());
    std::string details = space_ok ? format(s.check_body, free >= 0 ? gigabytes(free) : "?", ram, threads)
                                   : format(s.check_low_space, gigabytes(needed_gigabytes_));
    fx::text(list, fx::semibold(), px(12), ImVec2(pc.Min.x + px(24), pc.Min.y + px(38)), fx::kMuted, details.c_str(), card_width - px(44));
    static int tools_ready = -1;
    if (tools_ready < 0) {
        tools_ready = 1;
        for (const ToolStatus& tool : toolchain_.inspect()) {
            tools_ready = tools_ready && tool.usable ? 1 : 0;
        }
    }
    fx::panel(list, tools, fx::kPanel, px(18), tools_ready ? fx::kMint : fx::kCyan);
    ImVec2 badge(tools.Min.x + px(34), tools.GetCenter().y);
    list->AddCircleFilled(badge, px(14), fx::kInk, 20);
    list->AddCircleFilled(badge, px(12), tools_ready ? fx::kMint : fx::kCyan, 20);
    if (tools_ready) {
        fx::check(list, badge, px(13), fx::kInk, px(2.4f));
    } else {
        list->AddLine(badge - ImVec2(0, px(5)), badge + ImVec2(0, px(4)), fx::kInk, px(2.4f));
        list->AddLine(badge + ImVec2(-px(4), px(1)), badge + ImVec2(0, px(5)), fx::kInk, px(2.4f));
        list->AddLine(badge + ImVec2(px(4), px(1)), badge + ImVec2(0, px(5)), fx::kInk, px(2.4f));
    }
    fx::text(list, fx::extrabold(), px(15), ImVec2(tools.Min.x + px(58), tools.Min.y + px(14)), fx::kCream, s.tools_title);
    fx::text(list, fx::semibold(), px(12), ImVec2(tools.Min.x + px(58), tools.Min.y + px(38)), fx::kMuted, tools_ready ? s.tools_ready : s.tools_download,
             card_width - px(78));
    y += px(104);

    fx::text(list, fx::black(), px(12), ImVec2(left, y), fx::kDim, s.files_found);
    if (!scanner_.done() && !demo_view_ && extra_discs_.empty()) {
        fx::spinner(list, ImVec2(left + fx::text_size(fx::black(), px(12), s.files_found).x + px(18), y + px(7)), px(6), fx::kYellow);
    }
    y += px(24);

    std::vector<DiscInfo> discs = extra_discs_;
    for (const DiscInfo& found : scanner_.results()) {
        bool known = std::any_of(discs.begin(), discs.end(), [&](const DiscInfo& d) { return d.path == found.path; });
        if (!known) {
            discs.push_back(found);
        }
    }
    float list_bottom = area.Max.y - px(150);
    float row = px(76);
    if (discs.empty()) {
        ImRect empty(ImVec2(left, y), ImVec2(right, y + px(64)));
        fx::panel(list, empty, fx::alpha(fx::kPanel, 0.7f), px(18));
        const char* label = scanner_.done() ? s.files_none : s.files_scanning;
        fx::text(list, fx::semibold(), px(14), ImVec2(empty.Min.x + px(22), empty.GetCenter().y - px(9)), fx::kMuted, label);
        y += px(80);
    } else {
        size_t visible = static_cast<size_t>(std::max(1.0f, (list_bottom - y) / (row + px(10))));
        for (size_t i = 0; i < std::min(discs.size(), visible); i++) {
            const DiscInfo& disc = discs[i];
            bool chosen = selected_ && selected_->path == disc.path;
            ImRect card(ImVec2(left, y), ImVec2(right, y + row));
            ImGui::SetCursorScreenPos(card.Min);
            ImGui::PushID(static_cast<int>(i));
            bool clicked = ImGui::InvisibleButton("##disc", card.GetSize());
            bool hovered = ImGui::IsItemHovered();
            ImGui::PopID();
            if (hovered && disc.verdict == DiscVerdict::Supported) {
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            }
            if (clicked && disc.verdict == DiscVerdict::Supported) {
                selected_ = disc;
                fx::confetti_burst(ImVec2(card.Max.x - px(40), card.GetCenter().y), 18, 1.6f);
            }
            float hover = ui::animate(ImHashStr(("disc-hover" + utf8_of(disc.path)).c_str()), hovered ? 1.0f : 0.0f, 18.0f);
            ImU32 fill = chosen ? fx::kPanelHigh : fx::lerp(fx::kPanel, fx::kPanelHigh, hover * 0.6f);
            fx::panel(list, card, fill, px(18), verdict_color(disc.verdict));
            if (chosen) {
                list->AddRect(card.Min - ImVec2(px(3), px(3)), card.Max + ImVec2(px(3), px(3)), fx::alpha(fx::kYellow, 0.65f + 0.35f * fx::beat_pulse()), px(21), px(3));
            }
            float spin = chosen ? static_cast<float>(fx::time()) * 4.0f : 0.6f;
            fx::disc_icon(list, ImVec2(card.Min.x + px(48), card.GetCenter().y), px(24), spin);
            std::string name = utf8_of(disc.path.filename());
            float text_left = card.Min.x + px(88);
            float text_width = card.GetWidth() - px(88) - px(150);
            fx::text(list, fx::extrabold(), px(15.5f), ImVec2(text_left, card.Min.y + px(14)), fx::kCream, fit(fx::extrabold(), px(15.5f), name, text_width).c_str());
            fx::text(list, fx::semibold(), px(12.5f), ImVec2(text_left, card.Min.y + px(40)), verdict_color(disc.verdict),
                     fit(fx::semibold(), px(12.5f), verdict_text(disc), text_width).c_str());
            std::string meta = disc.format + "  ·  " + file_size(disc.size);
            ImVec2 meta_size = fx::text_size(fx::semibold(), px(12), meta.c_str());
            fx::text(list, fx::semibold(), px(12), ImVec2(card.Max.x - px(24) - meta_size.x - (chosen ? px(40) : 0.0f), card.GetCenter().y - meta_size.y * 0.5f),
                     fx::kDim, meta.c_str());
            if (chosen) {
                ImVec2 badge_center(card.Max.x - px(36), card.GetCenter().y);
                list->AddCircleFilled(badge_center, px(15), fx::kInk, 20);
                list->AddCircleFilled(badge_center, px(13), fx::kYellow, 20);
                fx::check(list, badge_center, px(14), fx::kInk, px(2.6f));
            }
            y += row + px(10);
        }
    }
    y += px(4);
    float x = left;
    fx::text(list, fx::semibold(), px(13.5f), ImVec2(x, y + px(9)), fx::kMuted, s.files_browse_hint);
    x += fx::text_size(fx::semibold(), px(13.5f), s.files_browse_hint).x + px(10);
    float browse_width = fx::text_size(fx::extrabold(), px(13.5f), s.files_browse).x + px(32);
    if (fx::ghost_button("browse", ImRect(ImVec2(x, y), ImVec2(x + browse_width, y + px(34))), s.files_browse, px(13.5f))) {
        browse_disc();
    }
    x += browse_width + px(10);
    fx::text(list, fx::semibold(), px(13.5f), ImVec2(x, y + px(9)), fx::kMuted, s.files_drop);

    bool back = false;
    bool next = false;
    footer(area, selected_ ? nullptr : s.files_pick_hint, s.back, s.next, selected_.has_value() && space_ok, false, back, next);
    if (back) {
        go(Screen::Home);
    }
    if (next) {
        go(Screen::Setup);
    }
}

void App::setup(const ImRect& area) {
    const Strings& s = tr();
    ImDrawList* list = ImGui::GetWindowDrawList();
    float left = area.Min.x + px(kMargin);
    float right = area.Max.x - px(kMargin);
    float y = area.Min.y + px(22);
    fx::text_outlined(list, fx::black(), px(32), ImVec2(left, y), s.setup_title, fx::kCream, fx::kYellow, fx::kInk, px(3), px(3));
    y += px(46);
    fx::text(list, fx::regular(), px(15), ImVec2(left, y), fx::kMuted, s.setup_body);
    y += px(40);

    ImRect folder(ImVec2(left, y), ImVec2(right, y + px(82)));
    fx::panel(list, folder, fx::kPanel, px(18), fx::kYellow);
    fx::text(list, fx::extrabold(), px(15), ImVec2(folder.Min.x + px(28), folder.Min.y + px(16)), fx::kCream, s.setup_folder);
    std::string where = shown_root();
    bool movable = project_.packaged || demo_active_;
    fx::text(list, fx::semibold(), px(13), ImVec2(folder.Min.x + px(28), folder.Min.y + px(46)), movable ? fx::kMuted : fx::kDim,
             fit(fx::semibold(), px(13), movable ? where : std::string(s.setup_folder_locked), folder.GetWidth() - px(200)).c_str());
    if (fx::ghost_button("change-folder", ImRect(ImVec2(folder.Max.x - px(140), folder.GetCenter().y - px(18)), ImVec2(folder.Max.x - px(24), folder.GetCenter().y + px(18))),
                         s.setup_change, px(13.5f), movable)) {
        browse_folder();
    }
    y += px(100);

    float half = (right - left - px(16)) * 0.5f;
    ImRect shortcut(ImVec2(left, y), ImVec2(left + half, y + px(96)));
    fx::panel(list, shortcut, fx::kPanel, px(18), fx::kCyan);
    fx::text(list, fx::extrabold(), px(15), ImVec2(shortcut.Min.x + px(28), shortcut.Min.y + px(16)), fx::kCream, s.setup_shortcut);
    fx::text(list, fx::semibold(), px(12.5f), ImVec2(shortcut.Min.x + px(28), shortcut.Min.y + px(44)), fx::kMuted, s.setup_shortcut_detail, half - px(130));
    shortcut_ = toggle("shortcut-toggle", ImVec2(shortcut.Max.x - px(80), shortcut.GetCenter().y - px(15)), shortcut_);

    ImRect language_card(ImVec2(left + half + px(16), y), ImVec2(right, y + px(96)));
    fx::panel(list, language_card, fx::kPanel, px(18), fx::kPink);
    fx::text(list, fx::extrabold(), px(15), ImVec2(language_card.Min.x + px(28), language_card.Min.y + px(16)), fx::kCream, s.setup_language);
    int chosen = segmented("language", ImVec2(language_card.Min.x + px(28), language_card.Min.y + px(46)), {"English", "Deutsch"},
                           language() == Language::German ? 1 : 0);
    if (chosen != (language() == Language::German ? 1 : 0)) {
        set_language(chosen == 1 ? Language::German : Language::English);
        set_pref("language", chosen == 1 ? "de" : "en");
    }
    y += px(116);

    if (selected_) {
        ImRect summary(ImVec2(left, y), ImVec2(right, y + px(64)));
        fx::panel(list, summary, fx::alpha(fx::kPanel, 0.75f), px(18));
        fx::disc_icon(list, ImVec2(summary.Min.x + px(38), summary.GetCenter().y), px(18), static_cast<float>(fx::time()) * 2.0f);
        std::string line = format(s.setup_summary, utf8_of(selected_->path.filename()));
        fx::text(list, fx::semibold(), px(14), ImVec2(summary.Min.x + px(70), summary.GetCenter().y - px(9)), fx::kCream,
                 fit(fx::semibold(), px(14), line, summary.GetWidth() - px(100)).c_str());
    }

    bool back = false;
    bool next = false;
    footer(area, nullptr, s.back, s.build_button, selected_.has_value(), true, back, next);
    if (back) {
        go(Screen::Files);
    }
    if (next) {
        start_build();
    }
}

void App::build(const ImRect& area) {
    const Strings& s = tr();
    ImDrawList* list = ImGui::GetWindowDrawList();
    RunnerView view = demo_view_ ? *demo_view_ : runner_.view();
    bool failed = outcome_ == Outcome::Failure || outcome_ == Outcome::Cancelled;
    float left = area.Min.x + px(kMargin);
    float right = area.Max.x - px(kMargin);
    float y = area.Min.y + px(22);
    fx::text_outlined(list, fx::black(), px(32), ImVec2(left, y), failed ? s.build_failed_title : s.build_title, fx::kCream, failed ? fx::kRed : fx::kYellow, fx::kInk, px(3),
                      px(3));
    y += px(46);
    fx::text(list, fx::regular(), px(15), ImVec2(left, y), fx::kMuted, failed ? (message_.empty() ? s.build_failed_body : message_.c_str()) : s.build_body,
             right - left);
    y += px(44);

    int steps = static_cast<int>(view.titles.size());
    int current = std::max(0, view.current);
    float fraction = 0.0f;
    if (steps > 0) {
        fraction = std::clamp(view.progress * steps - current, 0.0f, 1.0f);
    }
    ImRect track_panel(ImVec2(left, y), ImVec2(right, y + px(150)));
    fx::panel(list, track_panel, fx::kPanel, px(22));
    fx::rhythm_track(list, ImRect(track_panel.Min + ImVec2(px(24), px(18)), track_panel.Max - ImVec2(px(24), px(18))), std::max(steps, 1), current, fraction, failed,
                     view.outcome == Outcome::Success);
    // Current step and time left, top-left inside the panel.
    std::string step_name = current < steps ? view.titles[current] : "";
    fx::text(list, fx::black(), px(20), ImVec2(track_panel.Min.x + px(28), track_panel.Min.y + px(20)), failed ? fx::kRed : fx::kCream, step_name.c_str());
    char percent[16];
    std::snprintf(percent, sizeof(percent), "%d%%", static_cast<int>(std::round(view.progress * 100)));
    ImVec2 percent_size = fx::text_size(fx::black(), px(34), percent);
    fx::text_outlined(list, fx::black(), px(34), ImVec2(track_panel.Max.x - px(28) - percent_size.x, track_panel.Min.y + px(12)), percent, fx::kYellow, fx::kOrange,
                      fx::kInk, px(3), px(3));
    if (!failed) {
        std::string remaining = view.remaining_seconds > 0 ? format(s.build_remaining, minutes(view.remaining_seconds)) : std::string(s.build_almost);
        fx::text(list, fx::semibold(), px(13), ImVec2(track_panel.Min.x + px(28), track_panel.Min.y + px(50)), fx::kMuted, remaining.c_str());
    }
    y += px(170);

    // Step list in two columns, or the log.
    float log_bottom = area.Max.y - px(100);
    if (show_log_) {
        ImRect console(ImVec2(left, y), ImVec2(right, log_bottom));
        fx::panel(list, console, IM_COL32(18, 10, 28, 245), px(16));
        float line_height = px(17);
        int lines = std::max(1, static_cast<int>((console.GetHeight() - px(24)) / line_height));
        int first = std::max(0, static_cast<int>(log_.size()) - lines);
        float ly = console.Min.y + px(12);
        list->PushClipRect(console.Min, console.Max, true);
        for (int i = first; i < static_cast<int>(log_.size()); i++) {
            const std::string& line = log_[i];
            ImU32 color = line.rfind("> ", 0) == 0 ? fx::kYellow : (line.find("error") != std::string::npos || line.find("FAILED") != std::string::npos) ? fx::kRed
                                                                                                                                                            : fx::kMuted;
            fx::text(list, fx::regular(), px(12.5f), ImVec2(console.Min.x + px(18), ly), color, line.c_str());
            ly += line_height;
        }
        list->PopClipRect();
    } else {
        int columns = 2;
        int per_column = (steps + columns - 1) / columns;
        float column_width = (right - left) / columns;
        for (int i = 0; i < steps; i++) {
            int column = i / std::max(per_column, 1);
            int row = i % std::max(per_column, 1);
            ImVec2 at(left + column * column_width, y + row * px(26));
            ImVec2 icon(at.x + px(10), at.y + px(9));
            StepState state = i < static_cast<int>(view.states.size()) ? view.states[i] : StepState::Waiting;
            switch (state) {
            case StepState::Done:
                list->AddCircleFilled(icon, px(8), fx::kMint, 16);
                fx::check(list, icon, px(9), fx::kInk, px(2));
                break;
            case StepState::Running:
                fx::spinner(list, icon, px(7), fx::kYellow);
                break;
            case StepState::Failed:
                list->AddCircleFilled(icon, px(8), fx::kRed, 16);
                fx::cross(list, icon, px(9), fx::kInk, px(2));
                break;
            case StepState::Skipped:
                list->AddLine(icon - ImVec2(px(5), 0), icon + ImVec2(px(5), 0), fx::kDim, px(2));
                break;
            default:
                list->AddCircleFilled(icon, px(3), fx::kDim, 12);
                break;
            }
            ImU32 color = state == StepState::Running ? fx::kCream : state == StepState::Waiting || state == StepState::Skipped ? fx::kDim : fx::kMuted;
            fx::text(list, state == StepState::Running ? fx::extrabold() : fx::semibold(), px(13.5f), ImVec2(at.x + px(28), at.y), color, view.titles[i].c_str());
        }
    }

    float footer_y = area.Max.y - px(84);
    ImRect details(ImVec2(left, footer_y + px(12)), ImVec2(left + px(170), footer_y + px(50)));
    if (fx::ghost_button("details", details, show_log_ ? s.build_hide : s.build_details, px(13.5f))) {
        show_log_ = !show_log_;
    }
    if (failed) {
        bool back = false;
        bool retry = false;
        footer(area, nullptr, s.back, s.retry, true, false, back, retry);
        if (back) {
            outcome_ = Outcome::None;
            go(Screen::Setup);
        }
        if (retry && !demo_view_) {
            start_build();
        }
    } else if (fx::ghost_button("cancel", ImRect(ImVec2(right - px(130), footer_y + px(12)), ImVec2(right, footer_y + px(50))), s.build_cancel, px(13.5f))) {
        runner_.cancel();
    }
}

void App::done(const ImRect& area) {
    const Strings& s = tr();
    ImDrawList* list = ImGui::GetWindowDrawList();
    float h = area.GetHeight();
    float top = area.Min.y;
    float cx = area.GetCenter().x;
    if (screen_time_ < 0.05f) {
        ImVec2 size = ImGui::GetIO().DisplaySize;
        fx::confetti_burst(ImVec2(size.x * 0.2f, size.y), 80, 1.3f);
        fx::confetti_burst(ImVec2(size.x * 0.8f, size.y), 80, 1.3f);
    }
    float logo_size = std::min(px(70), h * 0.11f);
    fx::logo(list, ImVec2(cx - logo_size * 0.15f, top + h * 0.17f), logo_size);
    ImVec2 base(cx, top + h * 0.5f);
    fx::rings(list, base - ImVec2(0, px(52)), px(80), fx::kPink);
    fx::mascot(list, base, std::min(px(118), h * 0.19f), 1.0f);
    float y = top + h * 0.56f;
    float pop = 1.0f + 0.08f * fx::beat_pulse();
    ImVec2 title = fx::text_size(fx::black_italic(), px(44), s.done_title);
    int title_start = list->VtxBuffer.Size;
    fx::text_outlined(list, fx::black_italic(), px(44), ImVec2(cx - title.x * 0.5f, y), s.done_title, fx::kYellow, fx::kPink, fx::kInk, px(4), px(4));
    fx::transform(list, title_start, ImVec2(cx, y + title.y * 0.5f), 0.0f, ImVec2(pop, pop));
    y += px(64);
    centered_text(list, area, y, fx::regular(), px(16), fx::kMuted, s.done_body, std::min(px(600), area.GetWidth() - px(80)));
    y += px(48);
    ImRect play_button(ImVec2(centered_x(area, px(300)), y), ImVec2(centered_x(area, px(300)) + px(300), y + px(76)));
    if (fx::chunky_button("play-done", play_button, s.play, fx::kYellow, fx::kInk, true, px(32), true)) {
        play();
        go(Screen::Home);
    }
}

void App::settings_overlay(const ImRect& area) {
    const Strings& s = tr();
    ImDrawList* window_list = ImGui::GetWindowDrawList();
    window_list->AddRectFilled(ImVec2(area.Min.x, px(kTitlebar)), area.Max, fx::alpha(fx::kInk, 0.72f));
    bool backdrop = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    float width = std::min(px(600), area.GetWidth() - px(80));
    float height = px(430);
    ImVec2 min(centered_x(area, width), std::round(area.GetCenter().y - height * 0.5f + px(16)));
    ImRect box(min, min + ImVec2(width, height));
    fx::panel(window_list, box, IM_COL32(46, 26, 70, 252), px(26));
    float left = box.Min.x + px(32);
    float right = box.Max.x - px(32);
    float y = box.Min.y + px(26);
    fx::text_outlined(window_list, fx::black(), px(26), ImVec2(left, y), s.settings_title, fx::kCream, fx::kYellow, fx::kInk, px(2.5f), px(2.5f));
    if (fx::round_icon_button("settings-close", ImVec2(right - px(8), y + px(16)), px(17), fx::kIconClose, fx::kRed)) {
        settings_open_ = false;
    }
    y += px(54);
    fx::text(window_list, fx::extrabold(), px(14), ImVec2(left, y + px(9)), fx::kCream, s.settings_language);
    int chosen = segmented("settings-language", ImVec2(right - px(200), y), {"English", "Deutsch"}, language() == Language::German ? 1 : 0);
    if (chosen != (language() == Language::German ? 1 : 0)) {
        set_language(chosen == 1 ? Language::German : Language::English);
        set_pref("language", chosen == 1 ? "de" : "en");
    }
    y += px(54);
    fx::text(window_list, fx::extrabold(), px(14), ImVec2(left, y), fx::kCream, s.settings_install);
    y += px(22);
    fx::text(window_list, fx::semibold(), px(12.5f), ImVec2(left, y), fx::kMuted, fit(fx::semibold(), px(12.5f), shown_root(), right - left).c_str());
    y += px(34);
    float button_width = (right - left - px(24)) / 3.0f;
    if (fx::ghost_button("settings-folder", ImRect(ImVec2(left, y), ImVec2(left + button_width, y + px(38))), s.settings_open_folder, px(12.5f))) {
        open_folder(project_.root);
    }
    if (fx::ghost_button("settings-saves", ImRect(ImVec2(left + button_width + px(12), y), ImVec2(left + button_width * 2 + px(12), y + px(38))), s.settings_open_saves,
                         px(12.5f))) {
        open_folder(project_.nand_folder() / "title" / "00010000" / "534f4d45" / "data");
    }
    if (fx::ghost_button("settings-rebuild", ImRect(ImVec2(left + button_width * 2 + px(24), y), ImVec2(right, y + px(38))), s.settings_rebuild, px(12.5f))) {
        settings_open_ = false;
        go(Screen::Files);
    }
    y += px(62);
    window_list->AddLine(ImVec2(left, y), ImVec2(right, y), fx::alpha(fx::kCream, 0.12f), px(1.5f));
    y += px(18);
    fx::text(window_list, fx::extrabold(), px(14), ImVec2(left, y), fx::kCream, s.settings_about);
    y += px(26);
    fx::text(window_list, fx::regular(), px(13), ImVec2(left, y), fx::kMuted, s.about_body, right - left);
    y += fx::text_size(fx::regular(), px(13), s.about_body, right - left).y + px(14);
    fx::text(window_list, fx::semibold(), px(12), ImVec2(left, y), fx::kDim, s.legal, right - left);
    y += px(30);
    std::string version = std::string("Launcher ") + WP_LAUNCHER_VERSION + (demo_active_ ? std::string() : "  ·  " + payload_revision());
    fx::text(window_list, fx::semibold(), px(11.5f), ImVec2(left, box.Max.y - px(34)), fx::kDim, version.c_str());
    if (backdrop && !box.Contains(ImGui::GetIO().MousePos) && ImGui::GetIO().MousePos.y > px(kTitlebar)) {
        settings_open_ = false;
    }
}

void App::drop_overlay(const ImRect& area) {
    const Strings& s = tr();
    ImDrawList* list = ImGui::GetForegroundDrawList();
    list->AddRectFilled(area.Min, area.Max, fx::alpha(fx::kInk, 0.78f));
    ImRect zone(area.Min + ImVec2(px(40), px(84)), area.Max - ImVec2(px(40), px(40)));
    float dash = px(22);
    float offset = std::fmod(static_cast<float>(fx::time()) * px(60), dash * 2);
    ImU32 color = fx::alpha(fx::kYellow, 0.6f + 0.4f * fx::beat_pulse());
    for (float x = zone.Min.x - offset; x < zone.Max.x; x += dash * 2) {
        float a = std::max(x, zone.Min.x);
        float b = std::min(x + dash, zone.Max.x);
        if (b > a) {
            list->AddLine(ImVec2(a, zone.Min.y), ImVec2(b, zone.Min.y), color, px(4));
            list->AddLine(ImVec2(zone.Max.x - (a - zone.Min.x), zone.Max.y), ImVec2(zone.Max.x - (b - zone.Min.x), zone.Max.y), color, px(4));
        }
    }
    for (float y = zone.Min.y - offset; y < zone.Max.y; y += dash * 2) {
        float a = std::max(y, zone.Min.y);
        float b = std::min(y + dash, zone.Max.y);
        if (b > a) {
            list->AddLine(ImVec2(zone.Max.x, a), ImVec2(zone.Max.x, b), color, px(4));
            list->AddLine(ImVec2(zone.Min.x, zone.Max.y - (a - zone.Min.y)), ImVec2(zone.Min.x, zone.Max.y - (b - zone.Min.y)), color, px(4));
        }
    }
    ImVec2 center = zone.GetCenter();
    fx::disc_icon(list, center - ImVec2(0, px(40)), px(54), static_cast<float>(fx::time()) * 6.0f);
    ImVec2 title = fx::text_size(fx::black_italic(), px(38), s.drop_title);
    fx::text_outlined(list, fx::black_italic(), px(38), ImVec2(center.x - title.x * 0.5f, center.y + px(32)), s.drop_title, fx::kYellow, fx::kOrange, fx::kInk, px(3.5f),
                      px(3.5f));
    ImVec2 body = fx::text_size(fx::semibold(), px(15), s.drop_body);
    fx::text(list, fx::semibold(), px(15), ImVec2(center.x - body.x * 0.5f, center.y + px(88)), fx::kMuted, s.drop_body);
}

}
