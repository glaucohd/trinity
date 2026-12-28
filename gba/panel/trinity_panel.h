#pragma once

// Trinity: the panel HOME opens on the bottom screen.
// Drawing and decisions only, no hardware, so that gba/tests can run it on a computer.

#include <stdbool.h>
#include <stdint.h>

#define TRINITY_HOME_HOLD_FRAMES  (30u)  // hold HOME this long to leave the game
#define TRINITY_BRIGHTNESS_LEVELS (8)

// A 3DS frame buffer: columns from left to right, each from the bottom up, 240 pixels high.
typedef struct
{
	void *pixels;
	int width;
	bool bgr8;  // 3 bytes per pixel; otherwise 565 in 2 bytes
} TrinitySurface;

typedef enum
{
	TRINITY_SCREEN_OFF,
	TRINITY_SCREEN_MAIN,
	TRINITY_SCREEN_CONFIRM,
	TRINITY_SCREEN_SAVE_ERROR
} TrinityScreen;

typedef struct
{
	TrinityScreen screen;
	char title[256];
	const char *error;   // for TRINITY_SCREEN_SAVE_ERROR
	bool powerLeaves;    // on that screen, POWER now turns off without the save
	int brightness;      // 1 to TRINITY_BRIGHTNESS_LEVELS
	int battery;         // percent
	bool charging;
	int clock;           // minutes since midnight, or -1
	bool canResize;
	bool original;       // the game's own size instead of the full screen
	bool portuguese;     // otherwise English
} TrinityPanel;

typedef enum
{
	TRINITY_NOTHING,
	TRINITY_DARKER,
	TRINITY_BRIGHTER,
	TRINITY_RESIZE,          // `original` has the new choice
	TRINITY_SCREEN_CHANGED,
	TRINITY_LEAVE
} TrinityAction;

typedef enum { TRINITY_HOME_NONE, TRINITY_HOME_TAP, TRINITY_HOME_HOLD } TrinityHome;

// Call once per frame. A tap is reported when the button is released, a hold as soon as it is long enough.
TrinityHome trinityHomeStep(uint32_t *frames, bool held);

// Call once per frame. True once per touch: a finger that trembles is one touch, so that it cannot also press what
// appears under it. The first readings of a touch are not reliable and are skipped.
typedef struct { uint32_t held, released; bool used; } TrinityTouch;
bool trinityTouchStep(TrinityTouch *touch, bool touching);

// The file name of the game without folder and extension.
void trinityTitleFromPath(char title[256], const char *path);

// `rest` is what follows the game in Trinity's request: a line with the clock, then "en" or "pt". Older ones had no language.
bool trinityParsePortuguese(const char *rest);

// "HH:MM" to minutes, or -1.
int trinityParseClock(const char *text);

// Moves between screens by itself and reports what the engine has to do.
TrinityAction trinityPanelTouch(TrinityPanel *panel, int x, int y);

typedef enum { TRINITY_DRAW_ALL, TRINITY_DRAW_STATUS, TRINITY_DRAW_BRIGHTNESS, TRINITY_DRAW_SIZE } TrinityPart;
void trinityPanelDraw(const TrinitySurface *surface, const TrinityPanel *panel, TrinityPart part);
