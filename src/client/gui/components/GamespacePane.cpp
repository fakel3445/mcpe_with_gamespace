#include "GamespacePane.h"
#include "OptionsGroup.h"
#include "OptionsItem.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../gamespace/Gamespace.h"
#include "../screens/GamespaceSelectScreen.h"
#include "../screens/StatsScreen.h"
#include "../screens/AchievementsScreen.h"
#include "../../../locale/I18n.h"
#include "../../../platform/time.h"
#include "../../../platform/input/Mouse.h"
#include "../../renderer/Textures.h"
#include "../../renderer/gles.h"

namespace {

GamespacePane* g_pane = NULL;

typedef void (*GsAction)(Minecraft*);
typedef std::string (*GsCaption)();

/** A text button used on the Gamespace tab. The caption can change with the state. */
class GsButton: public GuiElement
{
public:
	GsButton(int w, int h, GsCaption caption, GsAction action)
	:	GuiElement(true, true, 0, 0, w, h), caption(caption), action(action) {}

	virtual void render(Minecraft* minecraft, int xm, int ym) {
		minecraft->textures->loadAndBindTexture("gui/touchgui.png");
		glColor4f2(1, 1, 1, 1);
		const bool hover = pointInside(xm, ym);
		if (hover) glColor4f2(0.8f, 0.8f, 1.0f, 1);
		blit(x, y, 66, 0, width, height, 66, 26);
		glColor4f2(1, 1, 1, 1);
		std::string text = caption();
		int tw = minecraft->font->width(text);
		minecraft->font->draw(text, (float)(x + (width - tw) / 2), (float)y + (height - 8) / 2, 0xffffffff, false);
	}

	virtual void mouseClicked(Minecraft* minecraft, int mx, int my, int buttonNum) {
		if (buttonNum != MouseAction::ACTION_LEFT || !pointInside(mx, my)) return;
		TextField::clearFocus();
		action(minecraft);
	}
private:
	GsCaption caption;
	GsAction action;
};

/** One line of status text, as wide as the group */
class GsStatusLine: public GuiElement
{
public:
	GsStatusLine() : GuiElement(false, true, 0, 0, 100, 10) {}
	virtual void render(Minecraft* minecraft, int xm, int ym) {
		std::string t = Gamespace::get().statusText();
		if (Gamespace::get().busy()) {
			static const char* dots[4] = { "", ".", "..", "..." };
			t += dots[(getTimeMs() / 400) % 4];
		}
		// cut to fit
		while (t.length() > 1 && minecraft->font->width(t) > width - 4)
			t.erase(t.length() - 1);
		minecraft->font->draw(t, (float)x, (float)y + 1, 0xffffd060, false);
	}
};

// --- captions ---
std::string capSignIn()  { return I18n::get(Gamespace::get().loggedIn() ? "gs.signout" : "gs.signin"); }
std::string capRegister(){ return I18n::get("gs.register"); }
std::string capNick()    { return I18n::get("gs.usename"); }
std::string capAuto()    { return I18n::get(Gamespace::get().autoSync() ? "options.on" : "options.off"); }
std::string capSync()    { return I18n::get("gs.sync"); }
std::string capShots()   { return I18n::get(Gamespace::get().includeShots() ? "options.on" : "options.off"); }
std::string capPick()    { return I18n::get("gs.pick.btn"); }
std::string capOpen()    { return I18n::get("gs.pick.btn"); }

// --- actions ---
void actSignIn(Minecraft* mc) {
	Gamespace& g = Gamespace::get();
	if (g.loggedIn()) { g.logout(); return; }
	if (g_pane) g.login(g_pane->name, g_pane->password);
}
void actRegister(Minecraft* mc) {
	if (g_pane) Gamespace::get().registerAccount(g_pane->name, g_pane->password);
}
void actNick(Minecraft* mc) {
	std::string u = Gamespace::get().user();
	if (!u.empty()) { mc->options.username = u.substr(0, 16); mc->options.save(); }
}
void actAuto(Minecraft* mc) { Gamespace::get().setAutoSync(!Gamespace::get().autoSync()); }
void actSync(Minecraft* mc) { Gamespace::get().syncNow(mc); }
void actShots(Minecraft* mc) { Gamespace::get().setIncludeShots(!Gamespace::get().includeShots()); }
void actStats(Minecraft* mc) { mc->setScreen(new StatsScreen()); }
void actAch(Minecraft* mc) { mc->setScreen(new AchievementsScreen()); }
void actPick(Minecraft* mc) { mc->setScreen(new GamespaceSelectScreen()); }

OptionsItem* addRow(OptionsGroup& group, const std::string& label, GuiElement* element) {
	OptionsItem* item = new OptionsItem(label, element);
	group.addChild(item);
	return item;
}

} // namespace

GamespacePane::GamespacePane(Minecraft* minecraft)
:	mc(minecraft), lastSignedIn(false), layoutDone(false)
{
	g_pane = this;
	OptionsGroup& group = createOptionsGroup("gs.title");

	GsStatusLine* status = new GsStatusLine();
	group.addChild(status);

	TextField* tfName = new TextField(&name, 16, 90, 16);
	TextField* tfPass = new TextField(&password, 64, 90, 16);
	tfPass->setFreeText(true);
	tfPass->setMasked(true);
	rowName = addRow(group, I18n::get("gs.account"), tfName);
	rowPass = addRow(group, I18n::get("gs.password"), tfPass);
	rowSignIn = addRow(group, "", new GsButton(90, 16, capSignIn, actSignIn));
	rowRegister = addRow(group, "", new GsButton(90, 16, capRegister, actRegister));
	rowNick = addRow(group, I18n::get("gs.nickname"), new GsButton(90, 16, capNick, actNick));
	rowAuto = addRow(group, I18n::get("gs.autosync"), new GsButton(90, 16, capAuto, actAuto));
	rowShots = addRow(group, I18n::get("gs.shots"), new GsButton(90, 16, capShots, actShots));
	rowSync = addRow(group, I18n::get("gs.worlds"), new GsButton(90, 16, capSync, actSync));
	rowPick = addRow(group, I18n::get("gs.pick"), new GsButton(90, 16, capPick, actPick));
	addRow(group, I18n::get("stats.title"), new GsButton(90, 16, capOpen, actStats));
	addRow(group, I18n::get("ach.title"), new GsButton(90, 16, capOpen, actAch));

	lastSignedIn = Gamespace::get().loggedIn();
	applyVisibility(lastSignedIn);
}

void GamespacePane::applyVisibility(bool signedIn) {
	rowName->visible = !signedIn;
	rowPass->visible = !signedIn;
	rowRegister->visible = !signedIn;
	rowNick->visible = signedIn;
	rowAuto->visible = signedIn;
	rowSync->visible = signedIn;
	rowShots->visible = signedIn;
	rowPick->visible = signedIn;
	rowSignIn->visible = true;
	if (signedIn) { password.clear(); } // never keep the password around
	setupPositions();
}

void GamespacePane::tick(Minecraft* minecraft) {
	bool signedIn = Gamespace::get().loggedIn();
	if (signedIn != lastSignedIn) {
		lastSignedIn = signedIn;
		TextField::clearFocus();
		applyVisibility(signedIn);
	}
	super::tick(minecraft);
}
