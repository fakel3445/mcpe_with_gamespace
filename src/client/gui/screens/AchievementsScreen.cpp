#include "AchievementsScreen.h"
#include "OptionsScreen.h"
#include "../../../locale/I18n.h"
#include "../components/Button.h"
#include "../components/ImageButton.h"
#include "../../Minecraft.h"
#include "../../Achievements.h"
#include <stdio.h>

static const int PER_PAGE = 5;

AchievementsScreen::AchievementsScreen() : bBack(0), bPrev(0), bNext(0), page(0) {}

AchievementsScreen::~AchievementsScreen() { delete bBack; delete bPrev; delete bNext; }

void AchievementsScreen::init() {
	if (minecraft->useTouchscreen()) {
		bBack = new Touch::TButton(1, I18n::get("stats.back"));
		bPrev = new Touch::TButton(2, "<");
		bNext = new Touch::TButton(3, ">");
	} else {
		bBack = new Button(1, I18n::get("stats.back"));
		bPrev = new Button(2, "<");
		bNext = new Button(3, ">");
	}
	buttons.push_back(bBack); buttons.push_back(bPrev); buttons.push_back(bNext);
	tabButtons.push_back(bPrev); tabButtons.push_back(bNext); tabButtons.push_back(bBack);
}

void AchievementsScreen::setupPositions() {
	bBack->width = 100; bPrev->width = 30; bNext->width = 30;
	bBack->x = (width - bBack->width) / 2;
	bBack->y = height - 32;
	bPrev->x = bBack->x - 34; bPrev->y = bBack->y;
	bNext->x = bBack->x + bBack->width + 4; bNext->y = bBack->y;
}

void AchievementsScreen::render(int xm, int ym, float a) {
	renderBackground();
	char head[96];
	sprintf(head, "%s  %d/%d", I18n::get("ach.title").c_str(), Achievements::count(), (int)Achievements::COUNT);
	drawCenteredString(font, head, width / 2, 10, 0xffffff);

	int first = page * PER_PAGE;
	int y = 30;
	int left = width / 2 - 130;
	for (int i = first; i < first + PER_PAGE && i < Achievements::COUNT; ++i) {
		bool got = Achievements::has(i);
		std::string key = std::string("ach.") + Achievements::id(i);
		drawString(font, std::string(got ? "[x] " : "[ ] ") + I18n::get(key + ".name"), left, y, got ? 0xffd060 : 0x888888);
		drawString(font, I18n::get(key + ".desc"), left + 18, y + 11, got ? 0xcccccc : 0x666666);
		y += 26;
	}
	super::render(xm, ym, a);
}

void AchievementsScreen::buttonClicked(Button* button) {
	int pages = (Achievements::COUNT + PER_PAGE - 1) / PER_PAGE;
	if (button->id == bBack->id) minecraft->setScreen(new OptionsScreen());
	else if (button->id == bPrev->id) page = (page + pages - 1) % pages;
	else if (button->id == bNext->id) page = (page + 1) % pages;
}
