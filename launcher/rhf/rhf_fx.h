#pragma once

#include <imgui.h>
#include <imgui_internal.h>

// Procedural visuals of the Rhythm Heaven Fever launcher: everything is drawn with ImGui draw lists, no
// image assets. A global beat clock (120 BPM) drives the bouncing, pulsing and twinkling.
namespace fx {

constexpr ImU32 kInk = IM_COL32(26, 14, 38, 255);
constexpr ImU32 kNightTop = IM_COL32(28, 12, 48, 255);
constexpr ImU32 kNightBottom = IM_COL32(72, 18, 78, 255);
constexpr ImU32 kPanel = IM_COL32(40, 22, 62, 236);
constexpr ImU32 kPanelHigh = IM_COL32(58, 32, 86, 240);
constexpr ImU32 kYellow = IM_COL32(255, 210, 63, 255);
constexpr ImU32 kOrange = IM_COL32(255, 138, 61, 255);
constexpr ImU32 kPink = IM_COL32(255, 79, 160, 255);
constexpr ImU32 kCyan = IM_COL32(62, 214, 255, 255);
constexpr ImU32 kMint = IM_COL32(107, 242, 180, 255);
constexpr ImU32 kPurple = IM_COL32(150, 98, 255, 255);
constexpr ImU32 kCream = IM_COL32(255, 246, 222, 255);
constexpr ImU32 kMuted = IM_COL32(200, 180, 225, 255);
constexpr ImU32 kDim = IM_COL32(140, 118, 170, 255);
constexpr ImU32 kRed = IM_COL32(255, 92, 92, 255);

void load_fonts();
ImFont* black();
ImFont* black_italic();
ImFont* extrabold();
ImFont* semibold();
ImFont* regular();

void tick(float delta);
double time();
float beat_phase();
int beat_index();
float beat_pulse();
float px(float value);
ImU32 alpha(ImU32 color, float a);
ImU32 lerp(ImU32 a, ImU32 b, float t);

// Rotates and scales the vertices added since `start` around `pivot`. Animate sizes with this, never with the
// font size: every new font size makes ImGui rasterize the glyphs again.
void transform(ImDrawList* list, int start, ImVec2 pivot, float angle, ImVec2 scale);

ImVec2 text_size(ImFont* font, float size, const char* text, float wrap = 0.0f);
void text(ImDrawList* list, ImFont* font, float size, ImVec2 pos, ImU32 color, const char* text, float wrap = 0.0f);
void text_outlined(ImDrawList* list, ImFont* font, float size, ImVec2 pos, const char* text, ImU32 top, ImU32 bottom, ImU32 outline, float thickness,
                   float shadow);

void background(ImDrawList* list, const ImRect& rect, ImVec2 focus, float energy);
void star(ImDrawList* list, ImVec2 center, float radius, float rotation, ImU32 fill, ImU32 outline, float thickness);
void note(ImDrawList* list, ImVec2 center, float size, float rotation, ImU32 fill, ImU32 outline);
void disc_icon(ImDrawList* list, ImVec2 center, float radius, float spin);
void rings(ImDrawList* list, ImVec2 center, float radius, ImU32 color);
void mascot(ImDrawList* list, ImVec2 base, float size, float excitement);
void logo(ImDrawList* list, ImVec2 center, float size);
void panel(ImDrawList* list, const ImRect& rect, ImU32 fill, float rounding, ImU32 accent = 0);
bool chunky_button(const char* id, const ImRect& rect, const char* label, ImU32 face, ImU32 label_color, bool enabled, float font_size, bool pulse);
bool ghost_button(const char* id, const ImRect& rect, const char* label, float font_size, bool enabled = true);
bool round_icon_button(const char* id, ImVec2 center, float radius, int icon, ImU32 hover);
void check(ImDrawList* list, ImVec2 center, float size, ImU32 color, float thickness);
void cross(ImDrawList* list, ImVec2 center, float size, ImU32 color, float thickness);
void spinner(ImDrawList* list, ImVec2 center, float radius, ImU32 color);
void rhythm_track(ImDrawList* list, const ImRect& rect, int steps, int current, float fraction, bool failed, bool finished);

void confetti_burst(ImVec2 origin, int count, float spread);
void confetti_draw(ImDrawList* list, float delta);
bool confetti_alive();

enum Icon { kIconClose, kIconMinimize, kIconGear, kIconFolder, kIconBack };

}
