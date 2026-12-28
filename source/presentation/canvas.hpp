#pragma once

#include <citro2d.h>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace trinity {

enum class Font { Title, Body, Small };  // 23, 16 and 12 px

// Owns the GPU context, both screens, fonts and textures. Positions are whole screen pixels.
// Assets have two texels per pixel and are averaged down, so they stay sharp when an emulator renders above 1x.
constexpr const char* kNoCover = "none";

class Canvas {
public:
    enum class Align { Left, Center, Right };
    enum class Icon { Wordmark, Star, Slashes, Gear };

    Canvas();
    ~Canvas();
    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    bool ready() const;

    void beginFrame();
    void beginTop();
    void beginBottom();
    void endFrame();

    void rect(int x, int y, int w, int h, u32 color);
    void roundRect(int x, int y, int w, int h, int radius, u32 color);  // radius 2, 4, 6, 8 or 9
    void line(int x0, int y0, int x1, int y1, u32 color);
    void outline(int x, int y, int w, int h, int radius, u32 color, u32 inside);

    // Centred vertically on `middle`; cut with an ellipsis when wider than maxWidth.
    void text(const std::string& value, int x, int middle, Font font, u32 color, Align align = Align::Left,
              int maxWidth = 400);
    int textWidth(const std::string& value, Font font) const;
    // A text ready to be drawn: already cut and measured, so that whoever needs the width does not measure it again.
    struct Line {
        std::string text;
        C2D_Font font;  // null: the console's own
        float scale;
        int width;
    };
    Line line(const std::string& value, Font font, int maxWidth) const;
    void text(const Line& line, int x, int middle, Font font, u32 color, Align align = Align::Left);
    std::vector<std::string> wrap(const std::string& value, Font font, int maxWidth, std::size_t maxLines) const;

    void icon(Icon icon, int x, int y, u32 color);
    void handheld(int x, int y);  // 44 x 25
    void key(char button, int middleX, int middleY, u32 color);  // A, B, X, Y, L or R

    // The front of a game's box, square, around a centre. `fade` goes from 0 to 1, where it is the background. A drawn
    // box stands in until the picture of that code is loaded, or if there is none;
    // a picture loaded as kNoCover replaces the drawn one.
    void cover(const std::string& code, float centreX, float centreY, float size, float fade);
    // Pictures are 256 x 256 RGB565 textures in GPU tile order, a few at a time. Loading one replaces a picture that
    // is not in `inUse`.
    bool hasCover(const std::string& code) const;
    // False while every picture that could go was in the last frame, which the GPU may still be drawing.
    bool roomForCover(const std::vector<std::string>& inUse) const;
    void loadCover(const std::string& code, const std::vector<u8>& pixels, const std::vector<std::string>& inUse);

private:
    C2D_Font fontFor(const std::string& value, Font font, float& scale) const;
    Line measure(std::string value, Font font) const;
    void sprite(std::size_t index, int x, int y, u32 color, bool flipX = false, bool flipY = false);

    C3D_RenderTarget* top_ = nullptr;
    C3D_RenderTarget* bottom_ = nullptr;
    C2D_TextBuf text_ = nullptr;
    C2D_SpriteSheet ui_ = nullptr;
    C2D_SpriteSheet covers_ = nullptr;
    C2D_Font fonts_[3] = {};
    struct Picture {
        std::string code;  // empty: free
        C3D_Tex texture;
        u32 drawnAt;  // number of the last frame it was in
    };
    static void smooth(C3D_Tex* texture);
    bool replaceable(const Picture& picture, const std::vector<std::string>& inUse) const;

    std::array<Picture, 9> pictures_ = {};
    u32 frame_ = 0;
};

}  // namespace trinity
