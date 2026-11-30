#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>
#include <string>

#include "payload.h"
#include "prefs.h"
#include "project.h"
#include "rhf_app.h"
#include "rhf_fx.h"
#include "rhf_text.h"
#include "subprocess.h"
#include "ui.h"

namespace {

constexpr float kTitlebar = 64.0f;
constexpr float kButtons = 150.0f;
constexpr float kResizeBorder = 6.0f;

Uint32 g_wake_event = 0;
std::atomic<bool> g_wake_pending{false};

Project locate_project() {
    Project project;
    if (find_checkout(project.root)) {
        return project;
    }
    project.packaged = payload_available();
    std::string root = pref("root");
    project.root = root.empty() ? default_install_folder() : path_from(root);
    return project;
}

SDL_HitTestResult hit_test(SDL_Window* window, const SDL_Point* area, void*) {
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(window, &width, &height);
    float bar = ui::px(kTitlebar);
    if (!(SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))) {
        int edge = static_cast<int>(ui::px(kResizeBorder));
        bool left = area->x < edge;
        bool right = area->x >= width - edge;
        bool top = area->y < edge;
        bool bottom = area->y >= height - edge;
        if (top && left) {
            return SDL_HITTEST_RESIZE_TOPLEFT;
        }
        if (top && right) {
            return SDL_HITTEST_RESIZE_TOPRIGHT;
        }
        if (bottom && left) {
            return SDL_HITTEST_RESIZE_BOTTOMLEFT;
        }
        if (bottom && right) {
            return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
        }
        if (top) {
            return SDL_HITTEST_RESIZE_TOP;
        }
        if (bottom) {
            return SDL_HITTEST_RESIZE_BOTTOM;
        }
        if (left) {
            return SDL_HITTEST_RESIZE_LEFT;
        }
        if (right) {
            return SDL_HITTEST_RESIZE_RIGHT;
        }
    }
    if (area->y < bar && area->x < width - ui::px(kButtons)) {
        return SDL_HITTEST_DRAGGABLE;
    }
    return SDL_HITTEST_NORMAL;
}

void render(SDL_Renderer* renderer) {
    ImGui::Render();
    ImGuiIO& io = ImGui::GetIO();
    SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
    SDL_SetRenderDrawColor(renderer, 28, 12, 48, 255);
    SDL_RenderClear(renderer);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
}

bool SDLCALL live_watch(void* data, SDL_Event* event) {
    switch (event->type) {
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_MOVED:
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        (*static_cast<std::function<void()>*>(data))();
        break;
    default:
        break;
    }
    return true;
}

bool save_picture(SDL_Renderer* renderer, const std::string& path) {
    SDL_Surface* surface = SDL_RenderReadPixels(renderer, nullptr);
    if (!surface) {
        return false;
    }
    bool saved = SDL_SavePNG(surface, path.c_str());
    SDL_DestroySurface(surface);
    return saved;
}

}

void rhf_wake_main_loop() {
    if (g_wake_event == 0) {
        g_wake_event = SDL_RegisterEvents(1);
    }
    if (!g_wake_pending.exchange(true)) {
        SDL_Event event{};
        event.type = g_wake_event;
        SDL_PushEvent(&event);
    }
}

int main(int argc, char** argv) {
    std::string screenshot_prefix;
    std::string language;
    std::string install_disc;
    std::string benchmark_file;
    std::string banner_file;
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--banner") == 0 && i + 1 < argc) {
            banner_file = argv[++i];
            continue;
        }
        if (std::strcmp(argv[i], "--benchmark") == 0 && i + 1 < argc) {
            benchmark_file = argv[++i];
            continue;
        }
        if (std::strcmp(argv[i], "--install") == 0 && i + 1 < argc) {
            install_disc = argv[++i];
            continue;
        }
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshot_prefix = argv[++i];
        } else if (std::strcmp(argv[i], "--language") == 0 && i + 1 < argc) {
            language = argv[++i];
        }
    }
    SDL_SetAppMetadata("Rhythm Heaven Fever Recomp", WP_LAUNCHER_VERSION, "io.github.rhf-recomp.launcher");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Rhythm Heaven Fever Recomp", SDL_GetError(), nullptr);
        return 1;
    }
    float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (scale <= 0.0f || !screenshot_prefix.empty() || !banner_file.empty()) {
        scale = 1.0f;
    }
    SDL_Window* window = SDL_CreateWindow("Rhythm Heaven Fever Recomp", static_cast<int>(1040 * scale), static_cast<int>(720 * scale),
                                          SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    if (!renderer) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Rhythm Heaven Fever Recomp", SDL_GetError(), nullptr);
        return 1;
    }
    if (!banner_file.empty()) {
        SDL_SetWindowSize(window, 1280, 400);
    } else {
        SDL_SetWindowMinimumSize(window, static_cast<int>(900 * scale), static_cast<int>(660 * scale));
    }
    SDL_SetWindowHitTest(window, hit_test, nullptr);
    // Without vsync (some drivers, remote desktop) the loop is limited to the display's refresh rate instead.
    bool synced = SDL_SetRenderVSync(renderer, 1);
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    float refresh = mode && mode->refresh_rate > 1.0f ? mode->refresh_rate : 60.0f;
    const Uint64 shortest_frame = static_cast<Uint64>(SDL_NS_PER_SECOND / refresh);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ui::set_dark(true);
    ui::apply_style(scale);
    ui::load_fonts();
    fx::load_fonts();
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);

    rhf::App app(window, locate_project());
    if (!language.empty()) {
        rhf::set_language(language == "de" ? rhf::Language::German : rhf::Language::English);
    }
    bool headless = !install_disc.empty();
    if (headless) {
        app.cli_install(path_from(install_disc));
    }

    Uint64 previous = SDL_GetTicksNS();
    bool running = true;
    int shot_page = 0;
    int shot_frames = 0;
    bool benchmark = !benchmark_file.empty();
    bool banner = !banner_file.empty();
    bool shooting = !screenshot_prefix.empty() || benchmark || banner;
    // Benchmark: every page is drawn without vsync and the time of each whole frame (including present) recorded.
    constexpr int kBenchmarkWarmup = 30;
    constexpr int kBenchmarkFrames = 240;
    std::vector<double> frame_times;
    std::string benchmark_report;
    if (benchmark) {
        SDL_SetRenderVSync(renderer, 0);
    }
    bool drawing = false;
    auto draw_frame = [&]() {
        if (drawing) {
            return;
        }
        drawing = true;
        Uint64 frame_start = SDL_GetTicksNS();
        Uint64 now = SDL_GetTicksNS();
        float delta = shooting ? 1.0f / 60.0f : static_cast<float>(now - previous) / 1e9f;
        previous = now;
        ui::begin_frame(delta);
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        if (shooting && !banner && shot_frames == 0) {
            app.demo(shot_page);
        }
        if (banner) {
            app.banner(delta);
        } else {
            app.frame(std::min(delta, 0.1f));
        }
        render(renderer);
        if (banner && ++shot_frames == 52) {
            save_picture(renderer, banner_file);
            running = false;
        } else if (!banner && !benchmark && shooting && ++shot_frames == 50) {
            save_picture(renderer, screenshot_prefix + std::to_string(shot_page) + ".png");
            shot_frames = 0;
            if (++shot_page == rhf::App::kDemoPages) {
                running = false;
            }
        }
        SDL_RenderPresent(renderer);
        drawing = false;
        if (benchmark) {
            if (shot_frames >= kBenchmarkWarmup) {
                frame_times.push_back(static_cast<double>(SDL_GetTicksNS() - frame_start) / 1e6);
            }
            if (++shot_frames == kBenchmarkWarmup + kBenchmarkFrames) {
                std::sort(frame_times.begin(), frame_times.end());
                double sum = 0.0;
                for (double value : frame_times) {
                    sum += value;
                }
                char line[160];
                std::snprintf(line, sizeof(line), "page %d  avg %.2f ms  p95 %.2f ms  max %.2f ms\n", shot_page, sum / frame_times.size(),
                              frame_times[frame_times.size() * 95 / 100], frame_times.back());
                benchmark_report += line;
                frame_times.clear();
                shot_frames = 0;
                if (++shot_page == rhf::App::kDemoPages) {
                    running = false;
                    std::FILE* file = std::fopen(benchmark_file.c_str(), "w");
                    if (file) {
                        std::fputs(benchmark_report.c_str(), file);
                        std::fclose(file);
                    }
                }
            }
        }
    };
    draw_frame();
    if (!shooting && !headless) {
        SDL_ShowWindow(window);
    }
    // Windows runs its own loop while a window is dragged or resized, so the main loop stops. These events still
    // arrive through an event watch during that loop, and each one draws a frame: the stage keeps moving.
    std::function<void()> live_frame = [&]() { draw_frame(); };
    SDL_AddEventWatch(live_watch, &live_frame);
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == g_wake_event && g_wake_event != 0) {
                g_wake_pending = false;
                continue;
            }
            if (!app.consume(event)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
            }
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                app.request_quit();
            }
        }
        SDL_WindowFlags flags = SDL_GetWindowFlags(window);
        if ((flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)) && !shooting) {
            // Nothing visible to animate: wake up rarely, the build keeps running on its own thread.
            SDL_WaitEventTimeout(nullptr, 100);
            continue;
        }
        Uint64 loop_start = SDL_GetTicksNS();
        draw_frame();
        if (headless) {
            SDL_Delay(50);
        } else if (!synced && !benchmark) {
            Uint64 spent = SDL_GetTicksNS() - loop_start;
            if (spent < shortest_frame) {
                SDL_DelayNS(shortest_frame - spent);
            }
        }
        if (app.quit()) {
            running = false;
        }
    }
    SDL_RemoveEventWatch(live_watch, &live_frame);
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return app.exit_code();
}
