#include "GamespaceSelectScreen.h"
#include "OptionsScreen.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../../locale/I18n.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include <ctime>
#include <cstdio>

static const int ROW_H = 14;

GamespaceSelectScreen::GamespaceSelectScreen()
:	bHeader(0, ""),
	bBack(1, I18n::get("gui.back")),
	bAll(2, I18n::get("gs.pick.all")),
	bUp(3, I18n::get("gs.pick.up")),
	bDown(4, I18n::get("gs.pick.down")),
	bRefresh(5, I18n::get("gs.pick.refresh")),
	bPrev(6, "<"),
	bNext(7, ">"),
	loaded(false),
	pendingRefresh(false),
	page(0)
{
}

void GamespaceSelectScreen::init()
{
	buttons.push_back(&bHeader);
	buttons.push_back(&bBack);
	buttons.push_back(&bAll);
	buttons.push_back(&bUp);
	buttons.push_back(&bDown);
	buttons.push_back(&bRefresh);
	buttons.push_back(&bPrev);
	buttons.push_back(&bNext);
	Gamespace::get().refreshItems(minecraft);
}

void GamespaceSelectScreen::setupPositions()
{
	bBack.x = 0; bBack.y = 0;
	bAll.width = 60; bAll.x = width - bAll.width; bAll.y = 0;
	bHeader.x = bBack.width; bHeader.y = 0;
	bHeader.width = width - bBack.width - bAll.width;

	const int by = height - 24;
	bPrev.width = 24; bNext.width = 24;
	bPrev.x = 0; bPrev.y = by;
	bNext.x = width - 24; bNext.y = by;
	int mid = width - 48;
	int w = mid / 3;
	bUp.width = w; bDown.width = w; bRefresh.width = mid - 2 * w;
	bUp.x = 24; bDown.x = 24 + w; bRefresh.x = 24 + 2 * w;
	bUp.y = bDown.y = bRefresh.y = by;
}

int GamespaceSelectScreen::listTop() { return 28; }

int GamespaceSelectScreen::rowsPerPage()
{
	int n = (height - 24 - 12 - listTop()) / ROW_H; // room for the status line above the buttons
	return n < 1 ? 1 : n;
}

void GamespaceSelectScreen::tick()
{
	if (!loaded && Gamespace::get().itemsReady()) {
		items = Gamespace::get().items();
		checked.assign(items.size(), 0);
		loaded = true;
		page = 0;
	}
	const bool idle = !Gamespace::get().busy();
	if (pendingRefresh && idle) { // a transfer finished: reload the list so the PC/Web marks are current
		pendingRefresh = false;
		Gamespace::get().refreshItems(minecraft, true);
	}
	bUp.active = bDown.active = bRefresh.active = idle;
	super::tick();
}

std::vector<GsItem> GamespaceSelectScreen::selected(bool forUpload)
{
	std::vector<GsItem> out;
	for (size_t i = 0; i < items.size() && i < checked.size(); ++i)
		if (checked[i] && (forUpload ? items[i].local : items[i].remote))
			out.push_back(items[i]);
	return out;
}

void GamespaceSelectScreen::goBack()
{
	minecraft->setScreen(new OptionsScreen());
}

bool GamespaceSelectScreen::handleBackEvent(bool isDown)
{
	if (!isDown) goBack();
	return true;
}

void GamespaceSelectScreen::keyPressed(int eventKey)
{
	if (eventKey == Keyboard::KEY_ESCAPE) { goBack(); return; }
	super::keyPressed(eventKey);
}

void GamespaceSelectScreen::buttonClicked(Button* button)
{
	const int pages = items.empty() ? 1 : ((int)items.size() + rowsPerPage() - 1) / rowsPerPage();
	if (button == &bBack) goBack();
	else if (button == &bPrev) { if (page > 0) --page; }
	else if (button == &bNext) { if (page + 1 < pages) ++page; }
	else if (button == &bAll) {
		bool any = false;
		for (size_t i = 0; i < checked.size(); ++i) if (!checked[i]) any = true;
		for (size_t i = 0; i < checked.size(); ++i) checked[i] = any ? 1 : 0;
	} else if (button == &bRefresh) {
		loaded = false;
		Gamespace::get().refreshItems(minecraft);
	} else if (button == &bUp) {
		std::vector<GsItem> sel = selected(true);
		Gamespace::get().transfer(minecraft, sel, true);
		loaded = false; // list is reloaded afterwards (see tick)
		pendingRefresh = true;
	} else if (button == &bDown) {
		std::vector<GsItem> sel = selected(false);
		Gamespace::get().transfer(minecraft, sel, false);
		loaded = false;
		pendingRefresh = true;
	}
}

void GamespaceSelectScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT && loaded) {
		const int per = rowsPerPage();
		const int first = page * per;
		for (int r = 0; r < per && first + r < (int)items.size(); ++r) {
			const int ry = listTop() + r * ROW_H;
			if (y >= ry && y < ry + ROW_H && x >= 4 && x < width - 4) {
				checked[first + r] = checked[first + r] ? 0 : 1;
				return;
			}
		}
	}
	super::mouseClicked(x, y, buttonNum);
}

static std::string dateText(unsigned int t)
{
	if (!t) return "";
	time_t tt = (time_t)t;
	struct tm* lt = localtime(&tt);
	if (!lt) return "";
	char buf[32];
	strftime(buf, sizeof(buf), "%d.%m.%y", lt);
	return buf;
}

void GamespaceSelectScreen::render(int xm, int ym, float a)
{
	renderBackground();
	bHeader.msg = I18n::get("gs.pick.title");
	super::render(xm, ym, a);

	Font* font = minecraft->font;
	const int per = rowsPerPage();
	const int pages = items.empty() ? 1 : ((int)items.size() + per - 1) / per;
	if (page >= pages) page = pages - 1;

	if (!loaded) {
		drawString(font, Gamespace::get().statusText(), 8, listTop() + 4, 0xffffd060);
	} else if (items.empty()) {
		drawString(font, I18n::get("gs.pick.empty"), 8, listTop() + 4, 0xffcccccc);
	} else {
		const int first = page * per;
		const std::string tagW = I18n::get("gs.tag.world"), tagS = I18n::get("gs.tag.shot"), tagL = I18n::get("gs.tag.lib"), markL = I18n::get("gs.tag.libmark");
		const std::string pc = I18n::get("gs.tag.pc"), web = I18n::get("gs.tag.web");
		for (int r = 0; r < per && first + r < (int)items.size(); ++r) {
			const int i = first + r;
			const GsItem& it = items[i];
			const int ry = listTop() + r * ROW_H;
			if (r % 2 == 0) fill(4, ry, width - 4, ry + ROW_H, 0x30ffffff);
			// checkbox
			fill(8, ry + 2, 18, ry + 12, 0xffffffff);
			fill(9, ry + 3, 17, ry + 11, checked[i] ? 0xff35a035 : 0xff202020);
			// right side: where the item exists (+ date)
			std::string where = (it.local ? pc : std::string()) + ((it.local && it.remote) ? "+" : "") + (it.remote ? (it.kind == 2 ? markL : web) : std::string());
			std::string date = dateText(it.local ? it.lmtime : it.rmtime);
			int rw = font->width(where) + 6;
			int dw = font->width(date) + 6;
			const bool showDate = width > 230;
			int rightEdge = width - 8;
			font->draw(where, (float)(rightEdge - font->width(where)), (float)(ry + 3), 0xff90d0ff, false);
			if (showDate) font->draw(date, (float)(rightEdge - rw - font->width(date)), (float)(ry + 3), 0xffa0a0a0, false);
			// name (cut to fit)
			std::string tag = it.kind == 0 ? tagW : (it.kind == 1 ? tagS : tagL);
			std::string name = it.kind == 2 ? tag + ": " + it.title + " (" + it.author + ")" : tag + ": " + it.id;
			int maxW = width - 8 - 24 - rw - (showDate ? dw : 0) - 6;
			while (name.length() > 4 && font->width(name) > maxW) name.erase(name.length() - 1);
			font->draw(name, 24.0f, (float)(ry + 3), it.kind == 0 ? 0xffffffff : (it.kind == 1 ? 0xffffe080 : 0xff90ee90), false);
		}
	}

	// status + page line above the buttons
	std::string st = Gamespace::get().statusText();
	if (Gamespace::get().busy()) st += "...";
	char pg[32]; sprintf(pg, "%d/%d", page + 1, pages);
	std::string pgs = pg;
	int pgw = font->width(pgs);
	while (st.length() > 1 && font->width(st) > width - pgw - 24) st.erase(st.length() - 1);
	drawString(font, st, 6, height - 24 - 10, 0xffffd060);
	drawString(font, pgs, width - pgw - 6, height - 24 - 10, 0xffcccccc);
}
