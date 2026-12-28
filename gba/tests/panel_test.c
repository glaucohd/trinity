#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arm11/trinity_panel.h"

static uint8_t pixels[400 * 240 * 3 + 64];

static TrinitySurface surface(const int width, const bool bgr8)
{
	memset(pixels, 0xA5, sizeof(pixels));
	return (TrinitySurface){pixels, width, bgr8};
}

static void intact(const TrinitySurface *s)  // nothing was written after the frame buffer
{
	for(size_t i = (size_t)s->width * 240 * (s->bgr8 ? 3 : 2); i < sizeof(pixels); i++) assert(pixels[i] == 0xA5);
}

static void save(const TrinitySurface *s, const char *folder, const char *name)
{
	if(folder == NULL) return;
	char path[512];
	snprintf(path, sizeof(path), "%s/%s.ppm", folder, name);
	FILE *f = fopen(path, "wb");
	assert(f != NULL);
	fprintf(f, "P6 %d 240 255\n", s->width);
	for(int y = 0; y < 240; y++)
		for(int x = 0; x < s->width; x++)
		{
			const int i = x * 240 + 239 - y;
			const uint16_t v = ((const uint16_t*)(const void*)pixels)[i];
			const uint8_t rgb[3] = {s->bgr8 ? pixels[i * 3 + 2] : (v>>11) * 255 / 31, s->bgr8 ? pixels[i * 3 + 1] : (v>>5 & 63) * 255 / 63,
			                        s->bgr8 ? pixels[i * 3] : (v & 31) * 255 / 31};
			fwrite(rgb, 1, 3, f);
		}
	fclose(f);
}

int main(int argc, char **argv)
{
	const char *folder = argc > 1 ? argv[1] : NULL;  // where to leave pictures to look at

	uint32_t frames = 0;
	assert(trinityHomeStep(&frames, false) == TRINITY_HOME_NONE);
	for(int i = 0; i < 5; i++) assert(trinityHomeStep(&frames, true) == TRINITY_HOME_NONE);
	assert(trinityHomeStep(&frames, false) == TRINITY_HOME_TAP && trinityHomeStep(&frames, false) == TRINITY_HOME_NONE);
	int holds = 0;
	for(int i = 1; i <= 500; i++)
		if(trinityHomeStep(&frames, true) == TRINITY_HOME_HOLD) { holds++; assert(i == (int)TRINITY_HOME_HOLD_FRAMES); }
	assert(holds == 1 && trinityHomeStep(&frames, false) == TRINITY_HOME_NONE);  // a hold that failed to save is no tap

	TrinityTouch touch = {0};
	int touches = 0;
	for(int i = 0; i < 400; i++) touches += trinityTouchStep(&touch, i % 100 < 40 && i % 7 != 0);  // four trembling touches
	assert(touches == 4);
	touch = (TrinityTouch){0};
	assert(!trinityTouchStep(&touch, true) && !trinityTouchStep(&touch, true) && trinityTouchStep(&touch, true));

	assert(trinityParseClock("21:45") == 21 * 60 + 45 && trinityParseClock("00:00\n") == 0);
	assert(trinityParseClock("") == -1 && trinityParseClock("24:00") == -1 && trinityParseClock("12:6") == -1);

	assert(trinityParsePortuguese("21:45\npt\n") && trinityParsePortuguese("\npt") && !trinityParsePortuguese("21:45\nen\n"));
	assert(!trinityParsePortuguese("21:45\n") && !trinityParsePortuguese("") && !trinityParsePortuguese("pt"));

	TrinityPanel p = {.screen = TRINITY_SCREEN_MAIN, .brightness = 5, .battery = 80, .clock = 21 * 60 + 45, .canResize = true};
	trinityTitleFromPath(p.title, "sdmc:/roms/gba/Mega Man Zero.gba");
	assert(strcmp(p.title, "Mega Man Zero") == 0);
	TrinitySurface s = surface(320, false);
	trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); intact(&s); save(&s, folder, "main");
	// Drawing only what changed gives the same picture as drawing everything.
	static uint8_t whole[320 * 240 * 2];
	p.brightness = 2; p.battery = 10; p.clock = 61; p.original = true;
	trinityPanelDraw(&s, &p, TRINITY_DRAW_BRIGHTNESS); trinityPanelDraw(&s, &p, TRINITY_DRAW_STATUS);
	trinityPanelDraw(&s, &p, TRINITY_DRAW_SIZE);
	memcpy(whole, pixels, sizeof(whole));
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL);
	assert(memcmp(whole, pixels, sizeof(whole)) == 0);

	const char *titles[] = {"The Legend of Zelda - The Minish Cap (PT-BR)", "Super Mario Advance 4 - Super Mario Bros. 3 + Super Mario World Edition",
	                        "UmNomeSemNenhumEspacoQueNaoCabeNaLinhaDeJeitoNenhum", "Ação \xE3\x83\x9D\xE3\x82\xB1 \xFF\xC3", "", " ", "  a"};
	for(size_t i = 0; i < sizeof(titles) / sizeof(*titles); i++)
	{
		strcpy(p.title, titles[i]);
		p.battery = (int)i * 20; p.charging = i == 3; p.clock = i == 4 ? -1 : 754;
		s = surface(320, false);
		trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); intact(&s);
		char name[16]; snprintf(name, sizeof(name), "title%zu", i); save(&s, folder, name);
	}
	char longPath[600] = "/";
	memset(longPath + 1, 'x', 500);
	trinityTitleFromPath(p.title, longPath);
	assert(strlen(p.title) == 255);

	strcpy(p.title, titles[0]);
	assert(p.original && trinityPanelTouch(&p, 230, 135) == TRINITY_NOTHING);
	assert(trinityPanelTouch(&p, 90, 135) == TRINITY_RESIZE && !p.original && trinityPanelTouch(&p, 90, 135) == TRINITY_NOTHING);
	assert(trinityPanelTouch(&p, 230, 135) == TRINITY_RESIZE && p.original);
	p.canResize = false; assert(trinityPanelTouch(&p, 90, 135) == TRINITY_NOTHING && p.original); p.canResize = true;
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); save(&s, folder, "original");
	assert(trinityPanelTouch(&p, 30, 100) == TRINITY_DARKER && trinityPanelTouch(&p, 270, 100) == TRINITY_BRIGHTER);
	assert(trinityPanelTouch(&p, 160, 100) == TRINITY_NOTHING && trinityPanelTouch(&p, 160, 5) == TRINITY_NOTHING);
	assert(trinityPanelTouch(&p, 240, 195) == TRINITY_SCREEN_CHANGED && p.screen == TRINITY_SCREEN_CONFIRM);
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); intact(&s); save(&s, folder, "confirm");
	assert(trinityPanelTouch(&p, 30, 100) == TRINITY_NOTHING && trinityPanelTouch(&p, 240, 195) == TRINITY_LEAVE);
	assert(trinityPanelTouch(&p, 60, 195) == TRINITY_SCREEN_CHANGED && p.screen == TRINITY_SCREEN_MAIN);
	assert(trinityPanelTouch(&p, 60, 195) == TRINITY_SCREEN_CHANGED && p.screen == TRINITY_SCREEN_OFF);
	assert(trinityPanelTouch(&p, 240, 195) == TRINITY_NOTHING);
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); assert(pixels[0] == 0xA5);  // off: nothing
	p.screen = TRINITY_SCREEN_SAVE_ERROR; p.error = "Disk error";
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); intact(&s); save(&s, folder, "error-home");
	p.powerLeaves = true;
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); intact(&s); save(&s, folder, "error");
	p.portuguese = true;
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); intact(&s); save(&s, folder, "error-pt");
	p.screen = TRINITY_SCREEN_CONFIRM;
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); intact(&s); save(&s, folder, "confirm-pt");
	p.screen = TRINITY_SCREEN_MAIN;
	s = surface(320, false); trinityPanelDraw(&s, &p, TRINITY_DRAW_ALL); intact(&s); save(&s, folder, "main-pt");
	p.screen = TRINITY_SCREEN_SAVE_ERROR;
	assert(trinityPanelTouch(&p, 240, 195) == TRINITY_LEAVE && p.screen == TRINITY_SCREEN_SAVE_ERROR);
	assert(trinityPanelTouch(&p, 60, 195) == TRINITY_SCREEN_CHANGED && p.screen == TRINITY_SCREEN_OFF);

	puts("Panel: HOME, touch, clock, titles and drawing passed");
	return 0;
}
