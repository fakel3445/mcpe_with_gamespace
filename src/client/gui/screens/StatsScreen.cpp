#include "StatsScreen.h"
#include "PauseScreen.h"
#include "../../../locale/I18n.h"
#include "../components/Button.h"
#include "../components/ImageButton.h"
#include "../../Minecraft.h"
#include "../../Stats.h"
#include <stdio.h>

StatsScreen::StatsScreen() : bBack(0) {}

StatsScreen::~StatsScreen() { delete bBack; }

void StatsScreen::init() {
	if (minecraft->useTouchscreen()) bBack = new Touch::TButton(1, I18n::get("stats.back"));
	else bBack = new Button(1, I18n::get("stats.back"));
	buttons.push_back(bBack);
	tabButtons.push_back(bBack);
}

void StatsScreen::setupPositions() {
	bBack->width = 160;
	bBack->x = (width - bBack->width) / 2;
	bBack->y = height - 40;
}

static std::string num(unsigned int v) { char b[16]; sprintf(b, "%u", v); return b; }

void StatsScreen::render(int xm, int ym, float a) {
	renderBackground();
	drawCenteredString(font, I18n::get("stats.title"), width / 2, 16, 0xffffff);

	struct Row { const char* key; std::string val; };
	Row rows[] = {
		{ "stats.playtime", Stats::formatPlayTime() },
		{ "stats.broken",   num(Stats::blocksBroken) },
		{ "stats.placed",   num(Stats::blocksPlaced) },
		{ "stats.mobs",     num(Stats::mobsKilled) },
		{ "stats.deaths",   num(Stats::deaths) },
		{ "stats.distance", num(Stats::distanceBlocks) }
	};
	int y = 40;
	int left = width / 2 - 100, right = width / 2 + 100;
	for (int i = 0; i < 6; ++i) {
		drawString(font, I18n::get(rows[i].key), left, y, 0xcccccc);
		drawString(font, rows[i].val, right - font->width(rows[i].val), y, 0xffffff);
		y += 14;
	}
	super::render(xm, ym, a);
}

void StatsScreen::buttonClicked(Button* button) {
	if (button->id == bBack->id) minecraft->setScreen(new PauseScreen(false));
}
