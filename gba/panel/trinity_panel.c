#include "arm11/trinity_panel.h"

#include <string.h>

typedef struct
{
	uint16_t code;
	uint16_t offset;
	uint8_t width, height;
	int8_t left, top;  // from the pen, on the baseline
	uint8_t advance;
} TrinityGlyph;

typedef struct { uint16_t first, count; } TrinityFace;

#include "arm11/trinity_panel_font.h"

#define HEIGHT (240)

enum
{
	BACKGROUND = 0x000000, SURFACE = 0x1A1E3D, RAISED = 0x3E4691, DIVIDER = 0x464D88, TEXT = 0xE3E6F6,
	SECONDARY = 0xB2B8DD, ACCENT = 0x9BA8F2, ON_ACCENT = 0x171A38, WARNING = 0xD9AD6B
};

typedef struct { int x, y, width, height; } Rect;

static const Rect kMinus = {24, 73, 44, 34}, kPlus = {252, 73, 44, 34};
static const Rect kLeft = {16, 177, 138, 36}, kRight = {166, 177, 138, 36};
static const Rect kSize = {16, 118, 288, 34}, kFull = {19, 121, 141, 28}, kOriginal = {160, 121, 141, 28};

// ---- Pixels ----

static int mix(const int below, const int above, const int alpha)  // alpha 0 to 15
{
	return below + (above - below) * alpha / 15;
}

static void blend(const TrinitySurface *s, const int x, const int y, const uint32_t color, const int alpha)
{
	if(x < 0 || x >= s->width || y < 0 || y >= HEIGHT || alpha <= 0) return;
	const int index = x * HEIGHT + HEIGHT - 1 - y;
	const int r = color>>16 & 0xFF, g = color>>8 & 0xFF, b = color & 0xFF;
	if(s->bgr8)
	{
		uint8_t *const p = (uint8_t*)s->pixels + index * 3;
		p[0] = mix(p[0], b, alpha);
		p[1] = mix(p[1], g, alpha);
		p[2] = mix(p[2], r, alpha);
	}
	else
	{
		uint16_t *const p = (uint16_t*)s->pixels + index;
		const int old = *p;
		*p = mix(old>>11, r>>3, alpha)<<11 | mix(old>>5 & 0x3F, g>>2, alpha)<<5 | mix(old & 0x1F, b>>3, alpha);
	}
}

static void fill(const TrinitySurface *s, const Rect r, const uint32_t color)
{
	for(int x = r.x; x < r.x + r.width; x++)
		for(int y = r.y; y < r.y + r.height; y++) blend(s, x, y, color, 15);
}

// How much of the pixel is inside a circle of this radius around (0, 0), from 16 samples. Units of 1/8 pixel.
static int coverage(const int dx, const int dy, const int radius)
{
	int inside = 0;
	for(int i = 0; i < 16; i++)
	{
		const int x = dx * 8 + (i & 3) * 2 + 1, y = dy * 8 + (i>>2) * 2 + 1;
		inside += x * x + y * y <= radius * radius * 64;
	}
	return inside > 15 ? 15 : inside;
}

static void roundRect(const TrinitySurface *s, const Rect r, const int radius, const uint32_t color)
{
	for(int x = 0; x < r.width; x++)
	{
		const int fromSide = x < r.width - 1 - x ? x : r.width - 1 - x;
		for(int y = 0; y < r.height; y++)
		{
			const int fromEnd = y < r.height - 1 - y ? y : r.height - 1 - y;
			const bool corner = fromSide < radius && fromEnd < radius;
			blend(s, r.x + x, r.y + y, color, corner ? coverage(radius - 1 - fromSide, radius - 1 - fromEnd, radius) : 15);
		}
	}
}

// ---- Letters ----

static const TrinityGlyph* glyphOf(const TrinityFace face, const uint32_t code)
{
	int low = face.first, high = face.first + face.count - 1;
	while(low <= high)
	{
		const int middle = (low + high) / 2;
		if(kGlyphs[middle].code == code) return &kGlyphs[middle];
		if(kGlyphs[middle].code < code) low = middle + 1;
		else                            high = middle - 1;
	}
	return code == '?' ? &kGlyphs[face.first] : glyphOf(face, '?');
}

// Never goes past the end of the text, even if it is not valid UTF-8.
static uint32_t nextCode(const char **const text)
{
	const uint8_t *p = (const uint8_t*)*text;
	uint32_t code = *p++;
	int more = code >= 0xF0 ? 3 : code >= 0xE0 ? 2 : code >= 0xC0 ? 1 : 0;
	if(code >= 0x80) code = more != 0 ? code & (0x3F>>more) : '?';
	for(; more > 0; more--)
	{
		if((*p & 0xC0) != 0x80) { code = '?'; break; }
		code = code<<6 | (*p++ & 0x3F);
	}
	*text = (const char*)p;
	return code;
}

static int textWidth(const TrinityFace face, const char *text, const char *const end)
{
	int quarters = 0;
	while(text < end) quarters += glyphOf(face, nextCode(&text))->advance;
	return (quarters + 3) / 4;
}

static int drawSpan(const TrinitySurface *s, const TrinityFace face, const int x, const int baseline, const char *text,
                    const char *const end, const uint32_t color)
{
	int quarters = x * 4;
	while(text < end)
	{
		const TrinityGlyph *const g = glyphOf(face, nextCode(&text));
		const uint8_t *const data = kGlyphData + g->offset;
		for(int i = 0; i < g->width * g->height; i++)
		{
			const int alpha = data[i / 2]>>(i % 2 * 4) & 15;
			blend(s, (quarters + 2) / 4 + g->left + i % g->width, baseline + g->top + i / g->width, color, alpha);
		}
		quarters += g->advance;
	}
	return (quarters + 3) / 4;
}

static void drawCentered(const TrinitySurface *s, const TrinityFace face, const int center, const int baseline,
                         const char *const text, const uint32_t color)
{
	const char *const end = text + strlen(text);
	drawSpan(s, face, center - textWidth(face, text, end) / 2, baseline, text, end, color);
}

// Draws what fits, with "..." when something is left out.
static void drawCut(const TrinitySurface *s, const TrinityFace face, const int x, const int baseline, const int room,
                    const char *const text, const uint32_t color)
{
	static const char kDots[] = "...";
	const char *end = text + strlen(text);
	const bool cut = textWidth(face, text, end) > room;
	if(cut)
	{
		const int left = room - textWidth(face, kDots, kDots + 3);
		const char *fits = text;
		for(const char *p = text; *p != '\0'; )
		{
			nextCode(&p);
			if(textWidth(face, text, p) > left) break;
			fits = p;
		}
		end = fits;
		while(end > text && end[-1] == ' ') end--;
	}
	const int after = drawSpan(s, face, x, baseline, text, end, color);
	if(cut) drawSpan(s, face, after, baseline, kDots, kDots + 3, color);
}

// ---- Panel ----

static void drawTitle(const TrinitySurface *s, const char *const title)
{
	const int room = 202;  // the clock and the battery start after it
	const char *const end = title + strlen(title);
	if(textWidth(kTitle, title, end) <= room)
	{
		drawSpan(s, kTitle, 16, 27, title, end, TEXT);
		return;
	}

	// Two lines, broken at the last space that fits.
	const char *split = NULL;
	for(const char *p = title; (p = strchr(p, ' ')) != NULL; p++)
	{
		if(textWidth(kTitleSmall, title, p) > room) break;
		if(p > title) split = p;
	}
	if(split == NULL) drawCut(s, kTitleSmall, 16, 26, room, title, TEXT);
	else if(textWidth(kTitleSmall, title, end) <= room) drawSpan(s, kTitleSmall, 16, 26, title, end, TEXT);
	else
	{
		drawSpan(s, kTitleSmall, 16, 18, title, split, TEXT);
		drawCut(s, kTitleSmall, 16, 34, room, split + 1, TEXT);
	}
}

static void drawStatus(const TrinitySurface *s, const TrinityPanel *panel)
{
	fill(s, (Rect){224, 8, 80, 30}, BACKGROUND);
	if(panel->clock >= 0)
	{
		const int hour = panel->clock / 60 % 24, minute = panel->clock % 60;
		const char text[] = {'0' + hour / 10, '0' + hour % 10, ':', '0' + minute / 10, '0' + minute % 10, '\0'};
		drawSpan(s, kText, 268 - textWidth(kText, text, text + 5), 26, text, text + 5, SECONDARY);
	}

	const bool low = panel->battery <= 15 && !panel->charging;
	roundRect(s, (Rect){276, 15, 25, 14}, 4, low ? WARNING : TEXT);
	roundRect(s, (Rect){278, 17, 21, 10}, 2, BACKGROUND);
	fill(s, (Rect){302, 19, 2, 6}, low ? WARNING : TEXT);
	const int bars = panel->battery > 60 ? 3 : panel->battery > 25 ? 2 : panel->battery > 5 ? 1 : 0;
	for(int i = 0; i < bars; i++) fill(s, (Rect){280 + i * 6, 19, 5, 6}, low ? WARNING : ACCENT);
	if(panel->charging)  // a small plus over the bars
	{
		fill(s, (Rect){284, 20, 9, 4}, BACKGROUND);
		fill(s, (Rect){286, 18, 5, 8}, BACKGROUND);
		fill(s, (Rect){285, 21, 7, 2}, TEXT);
		fill(s, (Rect){287, 19, 3, 6}, TEXT);
	}
}

static void drawBrightness(const TrinitySurface *s, const int level)
{
	for(int i = 0; i < TRINITY_BRIGHTNESS_LEVELS; i++)
	{
		const Rect r = {78 + i * 21, 81, 17, 18};
		fill(s, r, SURFACE);
		roundRect(s, r, 4, i < level ? ACCENT : RAISED);
	}
}

static void drawButton(const TrinitySurface *s, const Rect r, const char *const text, const bool main)
{
	roundRect(s, r, 10, main ? ACCENT : RAISED);
	drawCentered(s, kButton, r.x + r.width / 2, r.y + r.height / 2 + 5, text, main ? ON_ACCENT : TEXT);
}

static const char* say(const TrinityPanel *panel, const char *const english, const char *const portuguese)
{
	return panel->portuguese ? portuguese : english;
}

static void drawSize(const TrinitySurface *s, const TrinityPanel *panel)
{
	const bool original = panel->original;
	fill(s, kSize, BACKGROUND);
	roundRect(s, kSize, 10, SURFACE);
	roundRect(s, original ? kOriginal : kFull, 8, ACCENT);
	drawCentered(s, kButton, kFull.x + kFull.width / 2, kFull.y + 19, say(panel, "Full screen", "Tela cheia"), original ? SECONDARY : ON_ACCENT);
	drawCentered(s, kButton, kOriginal.x + kOriginal.width / 2, kOriginal.y + 19, "Original", original ? ON_ACCENT : SECONDARY);
}

static void drawSun(const TrinitySurface *s, const int x, const int y)
{
	roundRect(s, (Rect){x - 3, y - 3, 7, 7}, 3, SECONDARY);
	static const int8_t kRays[8][2] = {{0, -6}, {4, -4}, {6, 0}, {4, 4}, {0, 6}, {-4, 4}, {-6, 0}, {-4, -4}};
	for(int i = 0; i < 8; i++) blend(s, x + kRays[i][0], y + kRays[i][1], SECONDARY, 15);
}

void trinityPanelDraw(const TrinitySurface *s, const TrinityPanel *panel, const TrinityPart part)
{
	if(panel->screen == TRINITY_SCREEN_OFF) return;
	if(part == TRINITY_DRAW_STATUS) { drawStatus(s, panel); return; }
	if(part == TRINITY_DRAW_BRIGHTNESS)
	{
		if(panel->screen == TRINITY_SCREEN_MAIN) drawBrightness(s, panel->brightness);
		return;
	}
	if(part == TRINITY_DRAW_SIZE)
	{
		if(panel->screen == TRINITY_SCREEN_MAIN && panel->canResize) drawSize(s, panel);
		return;
	}

	fill(s, (Rect){0, 0, s->width, HEIGHT}, BACKGROUND);
	drawTitle(s, panel->title);
	drawStatus(s, panel);
	fill(s, (Rect){16, 42, 288, 1}, DIVIDER);

	const char *const brightness = say(panel, "Brightness of both screens", "Brilho das duas telas");
	switch(panel->screen)
	{
		case TRINITY_SCREEN_MAIN:
			roundRect(s, (Rect){16, 50, 288, 62}, 12, SURFACE);
			drawSun(s, 34, 62);
			drawSpan(s, kText, 46, 66, brightness, brightness + strlen(brightness), SECONDARY);
			roundRect(s, kMinus, 9, RAISED);
			roundRect(s, kPlus, 9, RAISED);
			fill(s, (Rect){kMinus.x + 15, kMinus.y + 16, 14, 2}, TEXT);
			fill(s, (Rect){kPlus.x + 15, kPlus.y + 16, 14, 2}, TEXT);
			fill(s, (Rect){kPlus.x + 21, kPlus.y + 10, 2, 14}, TEXT);
			drawBrightness(s, panel->brightness);
			if(panel->canResize) drawSize(s, panel);
			drawCentered(s, kText, 160, 168, say(panel, "Save inside the game before you leave.", "Antes de sair, salve dentro do jogo."), WARNING);
			drawButton(s, kLeft, say(panel, "Screen off", "Apagar tela"), false);
			drawButton(s, kRight, say(panel, "Leave game", "Sair do jogo"), false);
			drawCentered(s, kText, 160, 230, say(panel, "HOME: tap for screen off, hold to leave", "HOME: toque para apagar, segure para sair"), SECONDARY);
			break;
		case TRINITY_SCREEN_CONFIRM:
			drawCentered(s, kHeading, 160, 85, say(panel, "Leave the game?", "Sair do jogo?"), TEXT);
			drawCentered(s, kText, 160, 112, say(panel, "What you did not save inside", "O que você não salvou dentro"), SECONDARY);
			drawCentered(s, kText, 160, 129, say(panel, "the game will be lost.", "do jogo será perdido."), SECONDARY);
			drawButton(s, kLeft, say(panel, "Keep playing", "Continuar"), true);
			drawButton(s, kRight, say(panel, "Leave", "Sair"), false);
			drawCentered(s, kText, 160, 230, say(panel, "The console restarts into the HOME Menu", "O console reinicia e volta ao menu"), SECONDARY);
			break;
		default:
			drawCentered(s, kHeading, 160, 80, say(panel, "The save was not written", "O save não foi gravado"), WARNING);
			drawCentered(s, kText, 160, 106, say(panel, "The SD card did not answer. The game is still open.", "O cartão não respondeu. O jogo continua aberto."), TEXT);
			drawCentered(s, kText, 160, 126, panel->error != NULL ? panel->error : "", SECONDARY);
			drawCentered(s, kText, 160, 146, panel->powerLeaves ? say(panel, "POWER again: turns off and loses the save.", "POWER de novo: desliga e perde o save.")
			                                             : say(panel, "POWER: tries again too.", "POWER: também tenta de novo."), SECONDARY);
			drawButton(s, kLeft, say(panel, "Back to game", "Voltar ao jogo"), false);
			drawButton(s, kRight, say(panel, "Try again", "Tentar de novo"), true);
			drawCentered(s, kText, 160, 230, say(panel, "Hold HOME to try again", "Segure HOME para tentar de novo"), SECONDARY);
			break;
	}
}

static bool inside(const Rect r, const int x, const int y)
{
	const int slack = 4;  // the touch screen is read without the console's calibration
	return x >= r.x - slack && x < r.x + r.width + slack && y >= r.y - slack && y < r.y + r.height + slack;
}

TrinityAction trinityPanelTouch(TrinityPanel *panel, const int x, const int y)
{
	switch(panel->screen)
	{
		case TRINITY_SCREEN_MAIN:
			if(inside(kMinus, x, y)) return TRINITY_DARKER;
			if(inside(kPlus, x, y)) return TRINITY_BRIGHTER;
			if(panel->canResize && (inside(kFull, x, y) || inside(kOriginal, x, y)))
			{
				const bool original = x >= kOriginal.x;
				if(original == panel->original) return TRINITY_NOTHING;
				panel->original = original;
				return TRINITY_RESIZE;
			}
			if(inside(kLeft, x, y)) panel->screen = TRINITY_SCREEN_OFF;
			else if(inside(kRight, x, y)) panel->screen = TRINITY_SCREEN_CONFIRM;
			else return TRINITY_NOTHING;
			return TRINITY_SCREEN_CHANGED;
		case TRINITY_SCREEN_CONFIRM:
		case TRINITY_SCREEN_SAVE_ERROR:
			if(inside(kRight, x, y)) return TRINITY_LEAVE;
			if(!inside(kLeft, x, y)) return TRINITY_NOTHING;
			panel->screen = panel->screen == TRINITY_SCREEN_CONFIRM ? TRINITY_SCREEN_MAIN : TRINITY_SCREEN_OFF;
			return TRINITY_SCREEN_CHANGED;
		default:
			return TRINITY_NOTHING;
	}
}

TrinityHome trinityHomeStep(uint32_t *const frames, const bool held)
{
	if(held)
	{
		if(*frames <= TRINITY_HOME_HOLD_FRAMES) (*frames)++;
		return *frames == TRINITY_HOME_HOLD_FRAMES ? TRINITY_HOME_HOLD : TRINITY_HOME_NONE;
	}
	const bool tap = *frames > 0 && *frames < TRINITY_HOME_HOLD_FRAMES;
	*frames = 0;
	return tap ? TRINITY_HOME_TAP : TRINITY_HOME_NONE;
}

bool trinityTouchStep(TrinityTouch *const touch, const bool touching)
{
	if(!touching)
	{
		touch->held = 0;
		if(touch->released < 10) touch->released++;
		else                     touch->used = false;
		return false;
	}
	touch->released = 0;
	if(touch->used || ++touch->held < 3) return false;
	touch->used = true;
	return true;
}

void trinityTitleFromPath(char title[256], const char *const path)
{
	const char *const slash = strrchr(path, '/');
	const char *const name = slash != NULL ? slash + 1 : path;
	const char *const dot = strrchr(name, '.');
	size_t length = dot != NULL && dot > name ? (size_t)(dot - name) : strlen(name);
	if(length > 255) length = 255;
	memcpy(title, name, length);
	title[length] = '\0';
}

bool trinityParsePortuguese(const char *const rest)
{
	const char *const line = strchr(rest, '\n');
	return line != NULL && line[1] == 'p' && line[2] == 't';
}

int trinityParseClock(const char *const t)
{
	for(int i = 0; i < 5; i++)
		if(i == 2 ? t[i] != ':' : t[i] < '0' || t[i] > '9') return -1;
	const int hour = (t[0] - '0') * 10 + t[1] - '0', minute = (t[3] - '0') * 10 + t[4] - '0';
	return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}
