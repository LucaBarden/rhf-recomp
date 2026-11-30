#include "rhf_fx.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "embedded.h"
#include "gunzip.h"
#include "ui.h"

namespace fx {

namespace {

constexpr float kPi = 3.14159265358979f;
constexpr float kBpm = 120.0f;
constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255);

double g_time = 0.0;
ImFont* g_black = nullptr;
ImFont* g_black_italic = nullptr;
ImFont* g_extrabold = nullptr;

ImFont* add_font(const char* name) {
    static std::vector<std::vector<char>> storage;
    storage.push_back(gunzip(blob(name)));
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    config.OversampleH = 2;
    config.OversampleV = 2;
    std::vector<char>& data = storage.back();
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data.data(), static_cast<int>(data.size()), 16.0f, &config);
}

ImVec2 dir(float angle) {
    return ImVec2(std::cos(angle), std::sin(angle));
}

float hash01(int value) {
    std::uint32_t x = static_cast<std::uint32_t>(value) * 747796405u + 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    x = (x >> 22u) ^ x;
    return static_cast<float>(x & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
}

void transform_since(ImDrawList* list, int start, ImVec2 pivot, float angle, ImVec2 scale) {
    float c = std::cos(angle);
    float s = std::sin(angle);
    for (int i = start; i < list->VtxBuffer.Size; i++) {
        ImVec2 d = list->VtxBuffer[i].pos - pivot;
        d = ImVec2(d.x * scale.x, d.y * scale.y);
        list->VtxBuffer[i].pos = pivot + ImVec2(d.x * c - d.y * s, d.x * s + d.y * c);
    }
}

void star_points(ImVec2 center, float radius, float inner, float rotation, ImVec2* points) {
    for (int i = 0; i < 10; i++) {
        float r = (i % 2 == 0) ? radius : inner;
        points[i] = center + dir(rotation - kPi / 2 + i * kPi / 5) * r;
    }
}

struct Particle {
    ImVec2 pos;
    ImVec2 velocity;
    float rotation;
    float spin;
    float size;
    float life;
    ImU32 color;
    int shape;
};

std::vector<Particle> g_confetti;

const ImU32 kParty[] = {kYellow, kOrange, kPink, kCyan, kMint, kPurple, kCream};

}

void load_fonts() {
    g_black = add_font("font_black");
    g_black_italic = add_font("font_black_italic");
    g_extrabold = add_font("font_extrabold");
}

ImFont* black() {
    return g_black;
}

ImFont* black_italic() {
    return g_black_italic;
}

ImFont* extrabold() {
    return g_extrabold;
}

ImFont* semibold() {
    return ImGui::GetIO().Fonts->Fonts[1];
}

ImFont* regular() {
    return ImGui::GetIO().Fonts->Fonts[0];
}

void tick(float delta) {
    g_time += delta;
}

double time() {
    return g_time;
}

float beat_phase() {
    double beats = g_time * kBpm / 60.0;
    return static_cast<float>(beats - std::floor(beats));
}

int beat_index() {
    return static_cast<int>(std::floor(g_time * kBpm / 60.0));
}

float beat_pulse() {
    // A short rise (about 40 ms at 120 BPM) before the decay, so the pulse eases in instead of jumping.
    constexpr float kAttack = 0.08f;
    float phase = beat_phase();
    if (phase < kAttack) {
        float t = phase / kAttack;
        return t * t * (3.0f - 2.0f * t);
    }
    return std::exp(-(phase - kAttack) * 6.0f);
}

void transform(ImDrawList* list, int start, ImVec2 pivot, float angle, ImVec2 scale) {
    transform_since(list, start, pivot, angle, scale);
}

float px(float value) {
    return ui::px(value);
}

ImU32 alpha(ImU32 color, float a) {
    int base = static_cast<int>((color >> IM_COL32_A_SHIFT) & 0xFF);
    int value = std::clamp(static_cast<int>(base * a + 0.5f), 0, 255);
    return (color & ~IM_COL32_A_MASK) | (static_cast<ImU32>(value) << IM_COL32_A_SHIFT);
}

ImU32 lerp(ImU32 a, ImU32 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    ImVec4 x = ImGui::ColorConvertU32ToFloat4(a);
    ImVec4 y = ImGui::ColorConvertU32ToFloat4(b);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(x.x + (y.x - x.x) * t, x.y + (y.y - x.y) * t, x.z + (y.z - x.z) * t, x.w + (y.w - x.w) * t));
}

ImVec2 text_size(ImFont* font, float size, const char* value, float wrap) {
    return font->CalcTextSizeA(size, FLT_MAX, wrap, value);
}

void text(ImDrawList* list, ImFont* font, float size, ImVec2 pos, ImU32 color, const char* value, float wrap) {
    list->AddText(font, size, ImVec2(std::round(pos.x), std::round(pos.y)), color, value, nullptr, wrap);
}

void text_outlined(ImDrawList* list, ImFont* font, float size, ImVec2 pos, const char* value, ImU32 top, ImU32 bottom, ImU32 outline, float thickness,
                   float shadow) {
    constexpr int kDirections = 16;
    if (shadow > 0.0f) {
        for (int i = 0; i < kDirections; i++) {
            list->AddText(font, size, pos + ImVec2(0, shadow) + dir(i * 2 * kPi / kDirections) * thickness, alpha(outline, 0.55f), value);
        }
    }
    for (int i = 0; i < kDirections; i++) {
        list->AddText(font, size, pos + dir(i * 2 * kPi / kDirections) * thickness, outline, value);
    }
    int start = list->VtxBuffer.Size;
    list->AddText(font, size, pos, top, value);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(list, start, list->VtxBuffer.Size, pos + ImVec2(0, size * 0.2f), pos + ImVec2(0, size * 0.95f), top, bottom);
}

void star(ImDrawList* list, ImVec2 center, float radius, float rotation, ImU32 fill, ImU32 outline, float thickness) {
    ImVec2 points[10];
    star_points(center, radius, radius * 0.48f, rotation, points);
    for (int i = 0; i < 10; i++) {
        list->AddTriangleFilled(center, points[i], points[(i + 1) % 10], fill);
    }
    if (thickness > 0.0f) {
        list->AddPolyline(points, 10, outline, thickness, ImDrawFlags_Closed);
    }
}

void note(ImDrawList* list, ImVec2 center, float size, float rotation, ImU32 fill, ImU32 outline) {
    int start = list->VtxBuffer.Size;
    ImVec2 head = center + ImVec2(-size * 0.18f, size * 0.32f);
    ImVec2 stem_top = head + ImVec2(size * 0.24f, -size * 0.85f);
    float t = size * 0.11f;
    list->AddEllipseFilled(head, ImVec2(size * 0.27f + t, size * 0.2f + t), outline, -0.4f);
    list->AddLine(head + ImVec2(size * 0.24f, 0), stem_top, outline, t * 2.6f);
    list->AddBezierCubic(stem_top, stem_top + ImVec2(size * 0.1f, size * 0.12f), stem_top + ImVec2(size * 0.42f, size * 0.18f), stem_top + ImVec2(size * 0.3f, size * 0.5f),
                         outline, t * 2.6f);
    list->AddEllipseFilled(head, ImVec2(size * 0.27f, size * 0.2f), fill, -0.4f);
    list->AddLine(head + ImVec2(size * 0.24f, 0), stem_top, fill, t);
    list->AddBezierCubic(stem_top, stem_top + ImVec2(size * 0.1f, size * 0.12f), stem_top + ImVec2(size * 0.42f, size * 0.18f), stem_top + ImVec2(size * 0.3f, size * 0.5f),
                         fill, t);
    transform_since(list, start, center, rotation, ImVec2(1, 1));
}

void disc_icon(ImDrawList* list, ImVec2 center, float radius, float spin) {
    list->AddCircleFilled(center + ImVec2(0, px(3)), radius, alpha(kInk, 0.6f), 48);
    list->AddCircleFilled(center, radius, IM_COL32(236, 232, 246, 255), 48);
    for (int k = 0; k < 2; k++) {
        float a = spin + k * kPi;
        list->PathArcTo(center, radius * 0.66f, a, a + 1.1f, 20);
        list->PathStroke(alpha(k == 0 ? kCyan : kPink, 0.75f), radius * 0.32f);
    }
    list->AddCircleFilled(center, radius * 0.34f, IM_COL32(205, 198, 222, 255), 32);
    list->AddCircleFilled(center, radius * 0.13f, kPanel, 20);
    list->AddCircle(center, radius * 0.34f, alpha(kInk, 0.35f), 32, px(1.2f));
    list->AddCircle(center, radius, kInk, 48, px(2.5f));
}

void rings(ImDrawList* list, ImVec2 center, float radius, ImU32 color) {
    float phase = beat_phase();
    for (int k = 0; k < 3; k++) {
        float t = std::fmod(phase + k / 3.0f, 1.0f);
        float r = radius * (1.0f + t * 0.9f);
        list->AddCircle(center, r, alpha(color, (1.0f - t) * 0.45f), 96, px(3.0f) * (1.0f - t) + px(1));
    }
}

void background(ImDrawList* list, const ImRect& rect, ImVec2 focus, float energy) {
    float t = static_cast<float>(g_time);
    float pulse = beat_pulse();
    float w = rect.GetWidth();
    float h = rect.GetHeight();
    list->AddRectFilledMultiColor(rect.Min, rect.Max, kNightTop, kNightTop, kNightBottom, kNightBottom);

    // Sunburst from the focus point, turning slowly.
    float reach = std::max(w, h) * 1.4f;
    constexpr int kRays = 20;
    for (int i = 0; i < kRays; i++) {
        float a0 = t * 0.07f + i * 2 * kPi / kRays;
        float a1 = a0 + kPi / kRays;
        list->AddTriangleFilled(focus, focus + dir(a0) * reach, focus + dir(a1) * reach, alpha(i % 2 ? kPink : kOrange, 0.035f + 0.025f * energy * pulse));
    }

    // Warm glow behind the hero.
    constexpr int kGlow = 8;
    for (int k = kGlow - 1; k >= 0; k--) {
        float f = k / static_cast<float>(kGlow);
        float r = px(40) + f * px(380) * (1.0f + 0.05f * pulse * energy);
        list->AddCircleFilled(focus, r, alpha(lerp(kYellow, kPink, f), 0.085f * (1.0f - f) * (0.6f + 0.4f * energy)), 64);
    }

    // Diamond lattice drifting diagonally, swelling on the beat.
    float spacing = px(44);
    float drift = std::fmod(t * px(16), spacing);
    int columns = static_cast<int>(w / spacing) + 3;
    int rows = static_cast<int>(h / (spacing * 0.5f)) + 4;
    for (int row = 0; row < rows; row++) {
        for (int column = 0; column < columns; column++) {
            float cx = rect.Min.x + column * spacing + (row % 2 ? spacing * 0.5f : 0.0f) - drift;
            float cy = rect.Min.y + row * spacing * 0.5f - drift * 0.5f;
            float wave = 0.5f + 0.5f * std::sin(column * 0.6f + row * 0.35f - t * 2.2f);
            float d = px(2.2f) + px(2.6f) * wave * (0.5f + 0.5f * pulse);
            list->AddQuadFilled(ImVec2(cx, cy - d), ImVec2(cx + d, cy), ImVec2(cx, cy + d), ImVec2(cx - d, cy), alpha(kYellow, 0.05f + 0.06f * wave));
        }
    }

    // Equalizer along the bottom edge.
    constexpr int kBars = 56;
    float bar = w / kBars;
    for (int i = 0; i < kBars; i++) {
        float level = 0.5f + 0.5f * std::sin(t * 3.1f + i * 0.45f);
        level *= 0.45f + 0.55f * std::fabs(std::sin(i * 1.7f + t * 1.3f));
        float height = px(8) + px(54) * level * (0.65f + 0.35f * pulse * energy);
        ImVec2 min(rect.Min.x + i * bar + bar * 0.18f, rect.Max.y - height);
        ImVec2 max(rect.Min.x + (i + 1) * bar - bar * 0.18f, rect.Max.y + px(6));
        list->AddRectFilled(min, max, alpha(lerp(kCyan, kPink, i / static_cast<float>(kBars)), 0.2f), px(3));
        list->AddRectFilled(min, ImVec2(max.x, min.y + px(3)), alpha(kCream, 0.25f), px(2));
    }

    // Floating stars and sparkles.
    constexpr int kStars = 30;
    for (int i = 0; i < kStars; i++) {
        float u = hash01(i * 7 + 1);
        float v = hash01(i * 7 + 2);
        float speed = 0.012f + 0.03f * hash01(i * 7 + 3);
        float size = px(4) + px(12) * hash01(i * 7 + 4);
        ImU32 color = kParty[i % 6];
        float x = rect.Min.x + std::fmod(u + 0.02f * std::sin(t * 0.4f + i), 1.0f) * w;
        float y = rect.Max.y + px(20) - std::fmod(v + t * speed, 1.0f) * (h + px(40));
        float twinkle = 0.6f + 0.4f * std::sin(t * (1.5f + hash01(i * 7 + 5) * 2.0f) + i);
        if (i % 3 == 0) {
            float s = size * 0.5f * twinkle;
            list->AddQuadFilled(ImVec2(x, y - s * 2), ImVec2(x + s * 0.45f, y), ImVec2(x, y + s * 2), ImVec2(x - s * 0.45f, y), alpha(kCream, 0.5f * twinkle));
            list->AddQuadFilled(ImVec2(x - s * 2, y), ImVec2(x, y - s * 0.45f), ImVec2(x + s * 2, y), ImVec2(x, y + s * 0.45f), alpha(kCream, 0.5f * twinkle));
        } else {
            star(list, ImVec2(x, y), size * (0.85f + 0.15f * pulse), t * (0.3f + hash01(i)) + i, alpha(color, 0.18f + 0.3f * twinkle), 0, 0);
        }
    }
}

void mascot(ImDrawList* list, ImVec2 base, float size, float excitement) {
    float t = static_cast<float>(g_time);
    float phase = beat_phase();
    float pulse = beat_pulse();
    float hop = std::pow(std::sin(phase * kPi), 0.85f) * excitement;
    float r = size * 0.5f;
    ImVec2 squash(1.0f + 0.2f * pulse * excitement - 0.05f * hop, 1.0f - 0.17f * pulse * excitement + 0.08f * hop);
    float lift = hop * size * 0.32f;
    ImVec2 center = base - ImVec2(0, r * squash.y + lift);
    float tilt = std::sin(t * kPi * kBpm / 120.0f) * 0.08f * excitement;

    list->AddEllipseFilled(base + ImVec2(0, px(2)), ImVec2(r * 0.95f * (1.0f - 0.35f * hop), r * 0.2f * (1.0f - 0.3f * hop)), alpha(kInk, 0.45f), 0, 32);

    int start = list->VtxBuffer.Size;
    float outline = std::max(px(2.5f), size * 0.035f);
    // Feet.
    for (int side = -1; side <= 1; side += 2) {
        ImVec2 foot = center + ImVec2(side * r * 0.42f, r * squash.y * 0.92f);
        list->AddEllipseFilled(foot, ImVec2(r * 0.26f + outline, r * 0.14f + outline), kInk, 0, 20);
        list->AddEllipseFilled(foot, ImVec2(r * 0.26f, r * 0.14f), kOrange, 0, 20);
    }
    // Body with shading, highlight and outline.
    ImVec2 radii(r * squash.x, r * squash.y);
    list->AddEllipseFilled(center, radii + ImVec2(outline, outline), kInk, 0, 64);
    list->AddEllipseFilled(center, radii, kOrange, 0, 64);
    list->AddEllipseFilled(center - ImVec2(r * 0.07f, r * 0.09f), radii * 0.9f, kYellow, 0, 64);
    list->AddEllipseFilled(center - ImVec2(r * 0.38f, r * 0.45f), ImVec2(r * 0.2f, r * 0.12f), alpha(kWhite, 0.7f), -0.6f, 24);

    // Headphones.
    float band = r * 1.08f;
    list->PathArcTo(center + ImVec2(0, r * 0.05f), band, kPi * 1.08f, kPi * 1.92f, 32);
    list->PathStroke(kInk, outline * 3.4f);
    list->PathArcTo(center + ImVec2(0, r * 0.05f), band, kPi * 1.08f, kPi * 1.92f, 32);
    list->PathStroke(kPink, outline * 1.6f);
    for (int side = -1; side <= 1; side += 2) {
        ImVec2 cup = center + ImVec2(side * radii.x * 0.98f, -r * 0.02f);
        ImVec2 half(r * 0.17f, r * 0.3f);
        list->AddRectFilled(cup - half - ImVec2(outline, outline), cup + half + ImVec2(outline, outline), kInk, r * 0.2f);
        list->AddRectFilled(cup - half, cup + half, kPink, r * 0.16f);
        list->AddRectFilled(cup - ImVec2(half.x * 0.5f, half.y * 0.75f), cup + ImVec2(-half.x * 0.05f, -half.y * 0.2f), alpha(kWhite, 0.45f), r * 0.05f);
    }

    // Face: eyes that blink, cheeks and a mouth that opens on the beat.
    float blink_cycle = std::fmod(t, 3.7f);
    float blink = blink_cycle < 0.12f ? 0.15f : 1.0f;
    for (int side = -1; side <= 1; side += 2) {
        ImVec2 eye = center + ImVec2(side * r * 0.3f, -r * 0.12f);
        list->AddEllipseFilled(eye, ImVec2(r * 0.105f, r * 0.17f * blink), kInk, 0, 20);
        if (blink > 0.5f) {
            list->AddCircleFilled(eye + ImVec2(-r * 0.03f, -r * 0.06f), r * 0.04f, kWhite, 12);
        }
        list->AddEllipseFilled(center + ImVec2(side * r * 0.56f, r * 0.17f), ImVec2(r * 0.13f, r * 0.08f), alpha(kPink, 0.6f), 0, 16);
    }
    ImVec2 mouth = center + ImVec2(0, r * 0.2f);
    if (pulse * excitement > 0.45f) {
        float open = r * (0.1f + 0.1f * pulse);
        list->AddEllipseFilled(mouth + ImVec2(0, open * 0.4f), ImVec2(r * 0.17f, open), kInk, 0, 24);
        list->AddEllipseFilled(mouth + ImVec2(0, open * 0.9f), ImVec2(r * 0.1f, open * 0.45f), kPink, 0, 16);
    } else if (excitement < 0.01f) {
        list->PathArcTo(mouth + ImVec2(0, r * 0.16f), r * 0.15f, kPi * 1.2f, kPi * 1.8f, 16);
        list->PathStroke(kInk, outline * 1.1f);
        list->AddEllipseFilled(center + ImVec2(r * 0.42f, -r * 0.02f), ImVec2(r * 0.05f, r * 0.08f), kCyan, 0, 12);
    } else {
        list->PathArcTo(mouth - ImVec2(0, r * 0.06f), r * 0.17f, kPi * 0.15f, kPi * 0.85f, 16);
        list->PathStroke(kInk, outline * 1.1f);
    }
    transform_since(list, start, base, tilt, ImVec2(1, 1));

    // Notes floating up around it.
    if (excitement > 0.5f) {
        for (int k = 0; k < 4; k++) {
            float n = std::fmod(t * 0.33f + k * 0.25f, 1.0f);
            float side = k % 2 ? 1.0f : -1.0f;
            ImVec2 at = center + ImVec2(side * (r * 1.45f + n * r * 0.9f) + std::sin(k * 2.3f + n * 5.0f) * r * 0.25f, r * 0.2f - n * r * 1.5f);
            note(list, at, r * 0.42f, std::sin(n * 6.0f + k) * 0.3f, alpha(kParty[k + 1], std::sin(n * kPi)), alpha(kInk, std::sin(n * kPi)));
        }
    }
}

void logo(ImDrawList* list, ImVec2 center, float size) {
    float t = static_cast<float>(g_time);
    float phase = beat_phase();
    struct Line {
        const char* text;
        float scale;
        ImU32 top;
        ImU32 bottom;
    };
    const Line lines[] = {{"RHYTHM HEAVEN", 0.56f, kCream, kYellow}, {"FEVER", 1.0f, kYellow, kOrange}};
    float y = center.y - size * 0.82f;
    int letter_index = 0;
    float last_right = center.x;
    float last_top = y;
    for (const Line& line : lines) {
        float font_size = size * line.scale;
        float tracking = font_size * 0.02f;
        float width = 0.0f;
        for (const char* c = line.text; *c; c++) {
            char glyph[2] = {*c, 0};
            width += text_size(black_italic(), font_size, glyph).x + tracking;
        }
        float x = center.x - width * 0.5f;
        for (const char* c = line.text; *c; c++, letter_index++) {
            char glyph[2] = {*c, 0};
            ImVec2 glyph_size = text_size(black_italic(), font_size, glyph);
            if (*c != ' ') {
                float wave = std::sin((phase - letter_index * 0.06f) * 2 * kPi);
                float bounce = std::max(0.0f, wave) * font_size * 0.07f;
                ImVec2 pos(x, y - bounce);
                int start = list->VtxBuffer.Size;
                text_outlined(list, black_italic(), font_size, pos, glyph, line.top, line.bottom, kInk, font_size * 0.075f, font_size * 0.07f);
                float pop = 1.0f + 0.06f * std::max(0.0f, wave);
                transform_since(list, start, pos + glyph_size * 0.5f, std::sin(t * 2.0f + letter_index) * 0.05f, ImVec2(pop, pop));
            }
            x += glyph_size.x + tracking;
        }
        last_right = x;
        last_top = y;
        y += font_size * 0.92f;
    }
    // "RECOMP" badge, tilted, under the right end of FEVER.
    float badge_size = size * 0.24f;
    ImVec2 label = text_size(black(), badge_size, "RECOMP");
    ImVec2 half = ImVec2(label.x * 0.5f + badge_size * 0.55f, badge_size * 0.62f);
    ImVec2 badge_center(last_right + half.x * 0.75f, last_top + size * 0.86f);
    int start = list->VtxBuffer.Size;
    float o = px(3);
    list->AddRectFilled(badge_center - half + ImVec2(0, px(5)), badge_center + half + ImVec2(0, px(5)), kInk, half.y);
    list->AddRectFilled(badge_center - half - ImVec2(o, o), badge_center + half + ImVec2(o, o), kInk, half.y + o);
    list->AddRectFilled(badge_center - half, badge_center + half, kPink, half.y);
    list->AddRectFilled(badge_center - half + ImVec2(half.y * 0.6f, px(3)), ImVec2(badge_center.x + half.x - half.y * 0.6f, badge_center.y - px(1)), alpha(kWhite, 0.3f),
                        half.y);
    text(list, black(), badge_size, badge_center - label * 0.5f, kCream, "RECOMP");
    transform_since(list, start, badge_center, -0.12f + 0.04f * std::sin(t * 3.0f), ImVec2(1, 1) * (1.0f + 0.05f * beat_pulse()));
}

void panel(ImDrawList* list, const ImRect& rect, ImU32 fill, float rounding, ImU32 accent) {
    list->AddRectFilled(rect.Min + ImVec2(0, px(5)), rect.Max + ImVec2(0, px(5)), alpha(kInk, 0.6f), rounding);
    list->AddRectFilled(rect.Min, rect.Max, fill, rounding);
    if (accent) {
        list->AddRectFilled(rect.Min, ImVec2(rect.Min.x + px(7), rect.Max.y), accent, rounding, ImDrawFlags_RoundCornersLeft);
    }
    list->AddLine(ImVec2(rect.Min.x + rounding, rect.Min.y + px(1.5f)), ImVec2(rect.Max.x - rounding, rect.Min.y + px(1.5f)), alpha(kWhite, 0.09f), px(1.5f));
    list->AddRect(rect.Min, rect.Max, kInk, rounding, px(2.2f));
}

bool chunky_button(const char* id, const ImRect& rect, const char* label, ImU32 face, ImU32 label_color, bool enabled, float font_size, bool pulse) {
    ImGui::SetCursorScreenPos(rect.Min);
    ImGui::PushID(id);
    bool clicked = ImGui::InvisibleButton("##chunky", rect.GetSize());
    bool hovered = ImGui::IsItemHovered();
    bool held = ImGui::IsItemActive();
    ImGui::PopID();
    if (hovered && enabled) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    std::string key(id);
    float lift = ui::animate(ImHashStr((key + "#lift").c_str()), hovered && enabled ? 1.0f : 0.0f, 18.0f);
    float press = ui::animate(ImHashStr((key + "#press").c_str()), held && enabled ? 1.0f : 0.0f, 34.0f);
    ImDrawList* list = ImGui::GetWindowDrawList();
    float height = rect.GetHeight();
    float rounding = height * 0.5f;
    float depth = px(6);
    float offset = depth * press * 0.85f - px(3) * lift * (1.0f - press);
    ImU32 body = enabled ? lerp(face, kWhite, 0.14f * lift) : IM_COL32(110, 96, 130, 255);
    if (pulse && enabled) {
        float glow = beat_pulse();
        for (int k = 0; k < 4; k++) {
            float grow = px(4) + glow * px(12) + k * px(4);
            list->AddRect(rect.Min - ImVec2(grow, grow), rect.Max + ImVec2(grow, grow), alpha(face, (0.32f - k * 0.07f) * (0.35f + 0.65f * glow)), rounding + grow, px(3));
        }
    }
    list->AddRectFilled(rect.Min + ImVec2(0, depth), rect.Max + ImVec2(0, depth), kInk, rounding);
    ImRect face_rect(rect.Min + ImVec2(0, offset), rect.Max + ImVec2(0, offset));
    list->AddRectFilled(face_rect.Min, face_rect.Max, body, rounding);
    list->AddRectFilled(ImVec2(face_rect.Min.x, face_rect.Min.y + height * 0.55f), face_rect.Max, alpha(kInk, 0.12f), rounding, ImDrawFlags_RoundCornersBottom);
    list->AddRectFilled(face_rect.Min + ImVec2(rounding * 0.6f, px(5)), ImVec2(face_rect.Max.x - rounding * 0.6f, face_rect.Min.y + height * 0.36f), alpha(kWhite, 0.32f),
                        rounding);
    list->AddRect(face_rect.Min, face_rect.Max, kInk, rounding, px(3));
    ImVec2 size = text_size(black(), font_size, label);
    ImVec2 at = face_rect.GetCenter() - size * 0.5f + ImVec2(0, -px(1));
    int start = list->VtxBuffer.Size;
    text(list, black(), font_size, at, enabled ? label_color : IM_COL32(170, 158, 190, 255), label);
    if (pulse && enabled) {
        float pop = 1.0f + 0.05f * beat_pulse();
        transform_since(list, start, face_rect.GetCenter(), 0.0f, ImVec2(pop, pop));
    }
    return clicked && enabled;
}

bool ghost_button(const char* id, const ImRect& rect, const char* label, float font_size, bool enabled) {
    ImGui::SetCursorScreenPos(rect.Min);
    ImGui::PushID(id);
    bool clicked = ImGui::InvisibleButton("##ghost", rect.GetSize());
    bool hovered = ImGui::IsItemHovered() && enabled;
    ImGui::PopID();
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    ImDrawList* list = ImGui::GetWindowDrawList();
    float hover = ui::animate(ImHashStr((std::string(id) + "#ghost").c_str()), hovered ? 1.0f : 0.0f, 18.0f);
    list->AddRectFilled(rect.Min, rect.Max, alpha(kCream, 0.06f + 0.08f * hover), rect.GetHeight() * 0.5f);
    list->AddRect(rect.Min, rect.Max, alpha(kCream, 0.25f + 0.35f * hover), rect.GetHeight() * 0.5f, px(1.5f));
    ImVec2 size = text_size(extrabold(), font_size, label);
    text(list, extrabold(), font_size, rect.GetCenter() - size * 0.5f, enabled ? lerp(kMuted, kCream, hover) : kDim, label);
    return clicked && enabled;
}

bool round_icon_button(const char* id, ImVec2 center, float radius, int icon, ImU32 hover_color) {
    ImGui::SetCursorScreenPos(center - ImVec2(radius, radius));
    ImGui::PushID(id);
    bool clicked = ImGui::InvisibleButton("##icon", ImVec2(radius * 2, radius * 2));
    bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();
    if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    float hover = ui::animate(ImHashStr((std::string(id) + "#icon").c_str()), hovered ? 1.0f : 0.0f, 20.0f);
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddCircleFilled(center, radius, lerp(alpha(kCream, 0.08f), hover_color, hover), 32);
    ImU32 ink = lerp(kCream, kInk, hover);
    float s = radius * 0.36f;
    float t = px(2.2f);
    switch (icon) {
    case kIconClose:
        list->AddLine(center - ImVec2(s, s), center + ImVec2(s, s), ink, t);
        list->AddLine(center + ImVec2(-s, s), center + ImVec2(s, -s), ink, t);
        break;
    case kIconMinimize:
        list->AddLine(center - ImVec2(s, 0), center + ImVec2(s, 0), ink, t);
        break;
    case kIconGear: {
        float spin = static_cast<float>(g_time) * 0.6f * hover;
        for (int i = 0; i < 8; i++) {
            ImVec2 d = dir(spin + i * kPi / 4);
            list->AddLine(center + d * s * 0.9f, center + d * s * 1.45f, ink, t * 1.4f);
        }
        list->AddCircle(center, s * 0.95f, ink, 24, t);
        list->AddCircle(center, s * 0.4f, ink, 16, t);
        break;
    }
    case kIconFolder:
        list->AddRect(center + ImVec2(-s * 1.2f, -s * 0.6f), center + ImVec2(s * 1.2f, s * 0.9f), ink, px(2), t);
        list->AddLine(center + ImVec2(-s * 1.2f, -s * 0.6f), center + ImVec2(-s * 0.2f, -s * 0.6f), ink, t * 1.6f);
        break;
    case kIconBack:
        list->AddLine(center + ImVec2(s, 0), center - ImVec2(s, 0), ink, t);
        list->AddLine(center - ImVec2(s, 0), center + ImVec2(-s * 0.2f, -s * 0.8f), ink, t);
        list->AddLine(center - ImVec2(s, 0), center + ImVec2(-s * 0.2f, s * 0.8f), ink, t);
        break;
    default:
        break;
    }
    return clicked;
}

void check(ImDrawList* list, ImVec2 center, float size, ImU32 color, float thickness) {
    ImVec2 points[] = {center + ImVec2(-size * 0.5f, 0), center + ImVec2(-size * 0.12f, size * 0.38f), center + ImVec2(size * 0.52f, -size * 0.4f)};
    list->AddPolyline(points, 3, color, thickness);
}

void cross(ImDrawList* list, ImVec2 center, float size, ImU32 color, float thickness) {
    float s = size * 0.42f;
    list->AddLine(center - ImVec2(s, s), center + ImVec2(s, s), color, thickness);
    list->AddLine(center + ImVec2(-s, s), center + ImVec2(s, -s), color, thickness);
}

void spinner(ImDrawList* list, ImVec2 center, float radius, ImU32 color) {
    float start = static_cast<float>(g_time) * 7.0f;
    list->PathArcTo(center, radius, start, start + kPi * 1.3f, 20);
    list->PathStroke(color, px(3));
}

void rhythm_track(ImDrawList* list, const ImRect& rect, int steps, int current, float fraction, bool failed, bool finished) {
    steps = std::max(steps, 1);
    float y = rect.Max.y - px(16);
    float left = rect.Min.x + px(14);
    float right = rect.Max.x - px(14);
    float width = right - left;
    float progress = finished ? 1.0f : std::clamp((current + std::clamp(fraction, 0.0f, 1.0f)) / steps, 0.0f, 1.0f);
    float shown = ui::animate(ImHashStr("rhythm-track"), progress, 6.0f);
    float rail = px(16);
    list->AddRectFilled(ImVec2(left - px(3), y - rail * 0.5f - px(3) + px(4)), ImVec2(right + px(3), y + rail * 0.5f + px(3) + px(4)), alpha(kInk, 0.6f), rail);
    list->AddRectFilled(ImVec2(left - px(3), y - rail * 0.5f - px(3)), ImVec2(right + px(3), y + rail * 0.5f + px(3)), kInk, rail);
    list->AddRectFilled(ImVec2(left, y - rail * 0.5f), ImVec2(right, y + rail * 0.5f), IM_COL32(52, 30, 78, 255), rail);
    float fill_right = left + width * shown;
    if (fill_right > left + rail * 0.5f) {
        int start = list->VtxBuffer.Size;
        list->AddRectFilled(ImVec2(left, y - rail * 0.5f), ImVec2(fill_right, y + rail * 0.5f), kYellow, rail);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(list, start, list->VtxBuffer.Size, ImVec2(left, y), ImVec2(right, y), failed ? kRed : kYellow, failed ? kRed : kPink);
        // Moving stripes inside the filled part.
        float stripe = px(18);
        float drift = std::fmod(static_cast<float>(g_time) * px(40), stripe * 2);
        list->PushClipRect(ImVec2(left, y - rail * 0.5f), ImVec2(fill_right, y + rail * 0.5f), true);
        for (float x = left - stripe * 2 + drift; x < fill_right + stripe; x += stripe * 2) {
            list->AddQuadFilled(ImVec2(x, y + rail), ImVec2(x + stripe, y + rail), ImVec2(x + stripe * 2, y - rail), ImVec2(x + stripe, y - rail), alpha(kWhite, 0.16f));
        }
        list->PopClipRect();
        list->AddRectFilled(ImVec2(left + rail * 0.4f, y - rail * 0.32f), ImVec2(fill_right - rail * 0.4f, y - rail * 0.1f), alpha(kWhite, 0.35f), rail);
    }
    float pulse = beat_pulse();
    for (int i = 0; i < steps; i++) {
        ImVec2 at(left + width * (i + 1) / static_cast<float>(steps), y);
        bool done = finished || i < current;
        bool active = !finished && i == current;
        float radius = px(10) * (active ? 1.0f + 0.3f * pulse : 1.0f);
        list->AddCircleFilled(at, radius + px(3), kInk, 24);
        ImU32 fill = done ? kYellow : active ? (failed ? kRed : kPink) : IM_COL32(86, 60, 118, 255);
        list->AddCircleFilled(at, radius, fill, 24);
        if (done) {
            check(list, at, radius * 1.1f, kInk, px(2.6f));
        } else if (active && failed) {
            cross(list, at, radius * 1.2f, kInk, px(2.6f));
        }
    }
    mascot(list, ImVec2(left + width * shown, y - rail * 0.5f - px(2)), px(52), failed ? 0.0f : 1.0f);
}

void confetti_burst(ImVec2 origin, int count, float spread) {
    for (int i = 0; i < count; i++) {
        float angle = -kPi / 2 + (hash01(i * 13 + static_cast<int>(g_time * 1000)) - 0.5f) * spread;
        float speed = px(420) + px(620) * hash01(i * 13 + 7 + static_cast<int>(g_time * 977));
        Particle particle;
        particle.pos = origin;
        particle.velocity = dir(angle) * speed;
        particle.rotation = hash01(i * 5 + 3) * kPi;
        particle.spin = (hash01(i * 5 + 4) - 0.5f) * 14.0f;
        particle.size = px(5) + px(7) * hash01(i * 5 + 1);
        particle.life = 2.6f + hash01(i * 5 + 2) * 1.6f;
        particle.color = kParty[i % 7];
        particle.shape = i % 4;
        g_confetti.push_back(particle);
    }
}

void confetti_draw(ImDrawList* list, float delta) {
    for (Particle& particle : g_confetti) {
        particle.velocity.y += px(900) * delta;
        particle.velocity = particle.velocity * std::pow(0.35f, delta);
        particle.pos = particle.pos + particle.velocity * delta;
        particle.rotation += particle.spin * delta;
        particle.life -= delta;
        float a = std::clamp(particle.life, 0.0f, 1.0f);
        if (particle.shape == 0) {
            star(list, particle.pos, particle.size * 1.1f, particle.rotation, alpha(particle.color, a), alpha(kInk, a), px(1.5f));
        } else {
            float wobble = std::fabs(std::cos(particle.rotation * 1.7f));
            ImVec2 dx = dir(particle.rotation) * particle.size;
            ImVec2 dy = dir(particle.rotation + kPi / 2) * particle.size * 0.5f * wobble;
            list->AddQuadFilled(particle.pos - dx - dy, particle.pos + dx - dy, particle.pos + dx + dy, particle.pos - dx + dy, alpha(particle.color, a));
        }
    }
    g_confetti.erase(std::remove_if(g_confetti.begin(), g_confetti.end(), [](const Particle& p) { return p.life <= 0.0f; }), g_confetti.end());
}

bool confetti_alive() {
    return !g_confetti.empty();
}

}
