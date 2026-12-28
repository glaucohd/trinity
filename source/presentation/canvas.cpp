#include "presentation/canvas.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "covers.h"
#include "infrastructure/storage/cover_file.hpp"
#include "presentation/theme.hpp"
#include "ui.h"

extern "C" {
extern const u8 ui_t3x[], covers_t3x[], title_bcfnt[], body_bcfnt[], small_bcfnt[];
extern const u32 ui_t3x_size, covers_t3x_size, title_bcfnt_size, body_bcfnt_size, small_bcfnt_size;
}

namespace trinity {

namespace {
constexpr std::size_t kLumaLoads = 4 * 1024 * 1024;  // boot.firm has 300 KB and the engine 210 KB

constexpr std::size_t kGlyphsPerFrame = 2048;
constexpr int kPixels[] = {23, 16, 12};
constexpr float kSystemFontPixels = 25.0f;
constexpr float kAssetScale = 0.5f;
constexpr float kSharper = -0.4f;  // chosen by eye
constexpr const char* kEllipsis = "…";

std::size_t index(Font font) { return static_cast<std::size_t>(font); }

C2D_SpriteSheet loadSheet(const u8* data, u32 size) {
    C2D_SpriteSheet sheet = C2D_SpriteSheetLoadFromMem(data, size);
    if (sheet) C3D_TexSetFilter(C2D_SpriteSheetGetImage(sheet, 0).tex, GPU_LINEAR, GPU_LINEAR);
    return sheet;
}

// Figtree is baked with Latin letters only. Anything else, such as Japanese titles, uses the console's font.
bool coveredByFigtree(const std::string& value) {
    const auto* next = reinterpret_cast<const std::uint8_t*>(value.c_str());
    u32 code = 0;
    while (*next) {
        const ssize_t units = decode_utf8(&code, next);
        if (units <= 0) return true;  // malformed: the text parser stops there as well
        // Same set as assets/fonts/charset.txt.
        const bool latin = code < 0x7F || (code >= 0xA0 && code < 0x180);
        const bool mark = code == 0x2013 || code == 0x2014 || code == 0x2018 || code == 0x2019 || code == 0x201C ||
                          code == 0x201D || code == 0x2022 || code == 0x2026;
        if (!latin && !mark) return false;
        next += units;
    }
    return true;
}

}  // namespace

Canvas::Canvas() {
    // The last picture stays on the screens while the console changes to the GBA engine, and Luma loads itself and then
    // the engine from 0x20001000 on, which is where linear memory starts. Pictures there would be written over: with
    // one of the two buffers in the way, about every other game opened with garbage on the screen.
    void* const lumaWritesHere = linearAlloc(kLumaLoads);
    gfxInitDefault();
    linearFree(lumaWritesHere);  // free for textures, which nobody looks at by then
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE) || !C2D_Init(C2D_DEFAULT_MAX_OBJECTS)) return;  // ready() is false
    C2D_Prepare();
    top_ = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    bottom_ = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    text_ = C2D_TextBufNew(kGlyphsPerFrame);
    ui_ = loadSheet(ui_t3x, ui_t3x_size);
    covers_ = loadSheet(covers_t3x, covers_t3x_size);
    // The box fills its texture: past the edge comes the edge again, not citro2d's transparent border.
    if (covers_) {
        C3D_Tex* box = C2D_SpriteSheetGetImage(covers_, covers_idx).tex;
        C3D_TexSetWrap(box, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        smooth(box);
    }
    fonts_[index(Font::Title)] = C2D_FontLoadFromMem(title_bcfnt, title_bcfnt_size);
    fonts_[index(Font::Body)] = C2D_FontLoadFromMem(body_bcfnt, body_bcfnt_size);
    fonts_[index(Font::Small)] = C2D_FontLoadFromMem(small_bcfnt, small_bcfnt_size);
}

// Between the whole picture and its half, as close to the size on the screen as it gets. The bias keeps the large one crisp.
void Canvas::smooth(C3D_Tex* texture) {
    C3D_TexSetFilterMipmap(texture, GPU_LINEAR);
    C3D_TexSetLodBias(texture, kSharper);
}

Canvas::~Canvas() {
    for (Picture& picture : pictures_) {
        if (picture.texture.data) C3D_TexDelete(&picture.texture);
    }
    for (C2D_Font font : fonts_) {
        if (font) C2D_FontFree(font);
    }
    if (covers_) C2D_SpriteSheetFree(covers_);
    if (ui_) C2D_SpriteSheetFree(ui_);
    if (text_) C2D_TextBufDelete(text_);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
}

bool Canvas::ready() const {
    return top_ && bottom_ && text_ && ui_ && covers_ && fonts_[0] && fonts_[1] && fonts_[2];
}

void Canvas::beginFrame() {
    ++frame_;
    C2D_TextBufClear(text_);
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);  // waits for VBlank, so there is no busy loop
}

void Canvas::beginTop() {
    C2D_TargetClear(top_, theme::kBackground);
    C2D_SceneBegin(top_);
}

void Canvas::beginBottom() {
    C2D_TargetClear(bottom_, theme::kBackground);
    C2D_SceneBegin(bottom_);
}

void Canvas::endFrame() { C3D_FrameEnd(0); }

void Canvas::rect(int x, int y, int w, int h, u32 color) { C2D_DrawRectSolid(x, y, 0.0f, w, h, color); }

void Canvas::sprite(std::size_t index, int x, int y, u32 color, bool flipX, bool flipY) {
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, color, 1.0f);
    C2D_DrawImageAt(C2D_SpriteSheetGetImage(ui_, index), x, y, 0.0f, &tint, flipX ? -kAssetScale : kAssetScale,
                    flipY ? -kAssetScale : kAssetScale);
}

void Canvas::roundRect(int x, int y, int w, int h, int r, u32 color) {
    const std::size_t corner = r == 2 ? ui_corner2_idx : r == 4 ? ui_corner4_idx : r == 6 ? ui_corner6_idx : r == 8 ? ui_corner8_idx : ui_corner9_idx;
    sprite(corner, x, y, color);
    sprite(corner, x + w - r, y, color, true);
    sprite(corner, x, y + h - r, color, false, true);
    sprite(corner, x + w - r, y + h - r, color, true, true);
    if (w > 2 * r) rect(x + r, y, w - 2 * r, h, color);
    if (h > 2 * r) {
        rect(x, y + r, r, h - 2 * r, color);
        rect(x + w - r, y + r, r, h - 2 * r, color);
    }
}

void Canvas::outline(int x, int y, int w, int h, int r, u32 color, u32 inside) {
    roundRect(x, y, w, h, r, color);
    roundRect(x + 2, y + 2, w - 4, h - 4, r - 2, inside);
}

C2D_Font Canvas::fontFor(const std::string& value, Font font, float& scale) const {
    if (coveredByFigtree(value)) {
        scale = kAssetScale;
        return fonts_[index(font)];
    }
    scale = kPixels[index(font)] / kSystemFontPixels;
    return nullptr;  // system font
}

Canvas::Line Canvas::measure(std::string value, Font font) const {
    float scale = 1.0f;
    const C2D_Font used = fontFor(value, font, scale);
    float width = 0.0f;
    const auto* next = reinterpret_cast<const std::uint8_t*>(value.c_str());
    u32 code = 0;
    while (*next) {
        const ssize_t units = decode_utf8(&code, next);
        if (units <= 0) break;
        width += C2D_FontGetCharWidthInfo(used, C2D_FontGlyphIndexFromCodePoint(used, code))->charWidth * scale;
        next += units;
    }
    return {std::move(value), used, scale, static_cast<int>(width + 0.5f)};
}

int Canvas::textWidth(const std::string& value, Font font) const { return measure(value, font).width; }

Canvas::Line Canvas::line(const std::string& value, Font font, int maxWidth) const {
    Line whole = measure(value, font);
    if (whole.width <= maxWidth) return whole;
    // One pass: remember the last character after which the ellipsis still fits.
    const auto widthOf = [&](u32 code) {
        return C2D_FontGetCharWidthInfo(whole.font, C2D_FontGlyphIndexFromCodePoint(whole.font, code))->charWidth * whole.scale;
    };
    float width = widthOf(0x2026);
    std::size_t end = 0;
    u32 code = 0;
    while (end < value.size()) {
        const ssize_t units = decode_utf8(&code, reinterpret_cast<const std::uint8_t*>(value.c_str()) + end);
        if (units <= 0) break;
        width += widthOf(code);
        if (width > maxWidth) break;
        end += units;
    }
    std::string cut = value.substr(0, end);
    while (!cut.empty() && cut.back() == ' ') cut.pop_back();
    return measure(cut + kEllipsis, font);  // without the letters that were cut, it may be another font
}

std::vector<std::string> Canvas::wrap(const std::string& value, Font font, int maxWidth, std::size_t maxLines) const {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < value.size()) {
        if (lines.size() + 1 == maxLines) {
            lines.push_back(line(value.substr(start), font, maxWidth).text);
            break;
        }
        std::size_t end = value.find(' ', start);
        if (end == std::string::npos) end = value.size();
        while (end < value.size()) {
            std::size_t next = value.find(' ', end + 1);
            if (next == std::string::npos) next = value.size();
            if (textWidth(value.substr(start, next - start), font) > maxWidth) break;
            end = next;
        }
        lines.push_back(line(value.substr(start, end - start), font, maxWidth).text);
        start = end + 1;
    }
    return lines;
}

void Canvas::text(const std::string& value, int x, int middle, Font font, u32 color, Align align, int maxWidth) {
    text(line(value, font, maxWidth), x, middle, font, color, align);
}

void Canvas::text(const Line& line, int x, int middle, Font font, u32 color, Align align) {
    if (align != Align::Left) x -= align == Align::Center ? line.width / 2 : line.width;
    // Centre the capitals, not the line box, or labels look low inside their pills.
    const int ascent = static_cast<int>(C2D_FontGetInfo(line.font)->ascent * line.scale + 0.5f);
    const int capital = (kPixels[index(font)] * 7 + 5) / 10;
    C2D_Text parsed;
    C2D_TextFontParse(&parsed, line.font, text_, line.text.c_str());
    C2D_TextOptimize(&parsed);
    // citro2d stretches every font to 30 px cells; undo that so the size on screen is the one we baked.
    const float drawn = line.scale * C2D_FontGetInfo(line.font)->tglp->cellHeight / 30.0f;
    C2D_DrawText(&parsed, C2D_WithColor, x, middle - ascent + (capital + 1) / 2, 0.0f, drawn, drawn, color);
}

void Canvas::line(int x0, int y0, int x1, int y1, u32 color) {
    C2D_DrawLine(x0, y0, color, x1, y1, color, 1.0f, 0.0f);
}

void Canvas::icon(Icon icon, int x, int y, u32 color) {
    switch (icon) {
        case Icon::Wordmark: return sprite(ui_wordmark_idx, x, y, color);
        case Icon::Star: return sprite(ui_star_on_idx, x, y, color);
        case Icon::Slashes: return sprite(ui_slashes_idx, x, y, color);
        case Icon::Gear: return sprite(ui_gear_idx, x, y, color);
    }
}

void Canvas::key(char button, int middleX, int middleY, u32 color) {
    const std::size_t image = button == 'A' ? ui_key_a_idx : button == 'B' ? ui_key_b_idx : button == 'X' ? ui_key_x_idx : button == 'Y' ? ui_key_y_idx
                              : button == 'L' ? ui_key_l_idx : ui_key_r_idx;
    sprite(image, middleX - 9, middleY - 9, color);
}

void Canvas::handheld(int x, int y) {
    C2D_DrawImageAt(C2D_SpriteSheetGetImage(ui_, ui_gba_idx), x, y, 0.0f, nullptr, kAssetScale, kAssetScale);
}

void Canvas::cover(const std::string& code, float centreX, float centreY, float size, float fade) {
    const float x = centreX - size / 2, y = centreY - size / 2;
    // A soft shadow is all that separates overlapping boxes.
    for (int spread = 3; spread > 0; --spread) {
        const u32 shadow = C2D_Color32(0x0C, 0x12, 0x1C, static_cast<u8>(46 * (1 - fade)));
        C2D_DrawRectSolid(x - spread, y - spread + 1, 0.0f, size + 2 * spread, size + 2 * spread, shadow);
    }
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, theme::kBackground, fade);
    C2D_Image image = C2D_SpriteSheetGetImage(covers_, covers_idx);
    static constexpr Tex3DS_SubTexture kWhole = {256, 256, 0.0f, 1.0f, 1.0f, 0.0f};
    for (const std::string& wanted : {std::string(kNoCover), code}) {  // the last one found wins
        for (Picture& picture : pictures_) {
            if (wanted.empty() || picture.code != wanted) continue;
            image = {&picture.texture, &kWhole};
            picture.drawnAt = frame_;
        }
    }
    C2D_DrawImageAt(image, x, y, 0.0f, &tint, size / image.subtex->width, size / image.subtex->height);
}

bool Canvas::hasCover(const std::string& code) const {
    return std::any_of(pictures_.begin(), pictures_.end(), [&](const Picture& picture) { return picture.code == code; });
}

bool Canvas::replaceable(const Picture& picture, const std::vector<std::string>& inUse) const {
    if (!picture.texture.data) return true;
    return picture.drawnAt != frame_ && std::find(inUse.begin(), inUse.end(), picture.code) == inUse.end();
}

bool Canvas::roomForCover(const std::vector<std::string>& inUse) const {
    return std::any_of(pictures_.begin(), pictures_.end(), [&](const Picture& picture) { return replaceable(picture, inUse); });
}

void Canvas::loadCover(const std::string& code, const std::vector<u8>& pixels, const std::vector<std::string>& inUse) {
    if (pixels.size() != kCoverWithHalf || hasCover(code)) return;
    for (Picture& picture : pictures_) {
        if (!replaceable(picture, inUse)) continue;
        picture.code.clear();
        if (!picture.texture.data) {
            const C3D_TexInitParams whole = {256, 256, 1, GPU_RGB565, GPU_TEX_2D, false};  // and its half
            if (!C3D_TexInitWithParams(&picture.texture, nullptr, whole)) return;  // out of memory: the drawn box stays
            C3D_TexSetFilter(&picture.texture, GPU_LINEAR, GPU_LINEAR);
            smooth(&picture.texture);
        }
        std::copy(pixels.begin(), pixels.end(), static_cast<u8*>(picture.texture.data));
        C3D_TexFlush(&picture.texture);
        picture.code = code;
        return;
    }
}

}  // namespace trinity
