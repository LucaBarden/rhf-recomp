#pragma once

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <future>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "project.h"
#include "rhf_disc.h"
#include "runner.h"
#include "toolchain.h"

namespace rhf {

enum class Screen { Home, Files, Setup, Build, Done };

class App {
public:
    App(SDL_Window* window, Project project);

    void frame(float delta);
    bool consume(const SDL_Event& event);
    bool quit() const;
    void request_quit();

    // Screenshot tour: puts the launcher into a representative state for each page.
    static constexpr int kDemoPages = 9;
    void demo(int page);

    // Draws the README banner (logo, mascot and stage) instead of the launcher.
    void banner(float delta);

    // Converts a disc without any interaction (--install <disc>): returns false if the disc is not supported.
    bool cli_install(const std::filesystem::path& disc);
    int exit_code() const;

private:
    void titlebar(float width);
    void home(const ImRect& area);
    void files(const ImRect& area);
    void setup(const ImRect& area);
    void build(const ImRect& area);
    void done(const ImRect& area);
    void settings_overlay(const ImRect& area);
    void drop_overlay(const ImRect& area);
    void footer(const ImRect& area, const char* hint, const char* back, const char* next, bool next_enabled, bool next_pulse, bool& back_clicked,
                bool& next_clicked);

    void go(Screen screen);
    void use_root(const std::filesystem::path& root);
    void select_disc(const std::filesystem::path& path);
    void start_build();
    void finish_build();
    void play();
    void browse_disc();
    void browse_folder();
    void open_folder(const std::filesystem::path& path);
    void take_dialog_results();
    bool built() const;
    std::string shown_root() const;
    void refresh_install_state();
    void poll_install_state();
    void refresh_disk(float delta, bool force);

    SDL_Window* window_;
    Project project_;
    Toolchain toolchain_;
    Runner runner_;
    DiscScanner scanner_;
    std::vector<DiscInfo> extra_discs_;
    std::optional<DiscInfo> selected_;
    std::vector<std::string> log_;
    Screen screen_ = Screen::Home;
    float screen_time_ = 0.0f;
    float transition_ = 1.0f;
    bool settings_open_ = false;
    bool dragging_ = false;
    bool show_log_ = false;
    bool shortcut_ = true;
    bool quit_ = false;
    bool was_running_ = false;
    Outcome outcome_ = Outcome::None;
    std::string message_;
    std::mutex dialog_mutex_;
    std::string dialog_disc_;
    std::string dialog_folder_;
    std::optional<RunnerView> demo_view_;
    bool demo_built_ = false;
    bool demo_settings_ = false;
    bool demo_active_ = false;
    bool cli_ = false;
    int exit_code_ = 0;
    // Whether a current build is installed: hashing the translation inputs takes ~70 ms, so it runs on a thread
    // when the folder changes or a build ends, never per frame. The last answer is kept in the preferences, so
    // the home screen is right on the first frame.
    std::future<bool> install_check_;
    bool installed_ = false;
    // Free and needed disk space, refreshed every two seconds.
    double free_gigabytes_ = -1.0;
    double needed_gigabytes_ = 5.0;
    float disk_timer_ = 0.0f;
};

}
