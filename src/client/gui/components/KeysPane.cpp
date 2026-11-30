#include "KeysPane.h"
#include "OptionsGroup.h"
#include "OptionsItem.h"
#include "KeyNames.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../Options.h"
#include "../../../locale/I18n.h"
#include "../../../platform/input/Mouse.h"
#include "../../renderer/Textures.h"
#include "../../renderer/gles.h"

KeyBindButton* KeyBindButton::waiting = NULL;

KeyBindButton::KeyBindButton(int index, int w, int h)
:	GuiElement(true, true, 0, 0, w, h), index(index)
{
}

void KeyBindButton::render(Minecraft* minecraft, int xm, int ym)
{
	minecraft->textures->loadAndBindTexture("gui/touchgui.png");
	const bool isWaiting = (waiting == this);
	if (isWaiting) glColor4f2(1.0f, 0.85f, 0.3f, 1);
	else if (pointInside(xm, ym)) glColor4f2(0.8f, 0.8f, 1.0f, 1);
	else glColor4f2(1, 1, 1, 1);
	blit(x, y, 66, 0, width, height, 66, 26);
	glColor4f2(1, 1, 1, 1);
	std::string text = isWaiting ? "> ? <" : keyName(minecraft->options.keyMappings[index]->key);
	int tw = minecraft->font->width(text);
	minecraft->font->draw(text, (float)(x + (width - tw) / 2), (float)y + (height - 8) / 2, isWaiting ? 0xffffd060 : 0xffffffff, false);
}

void KeyBindButton::mouseClicked(Minecraft* minecraft, int mx, int my, int buttonNum)
{
	if (buttonNum != MouseAction::ACTION_LEFT) return;
	if (pointInside(mx, my)) waiting = (waiting == this) ? NULL : this;
	else if (waiting == this) waiting = NULL;
}

bool KeyBindButton::handleKey(Minecraft* minecraft, int key)
{
	if (!waiting) return false;
	KeyBindButton* b = waiting;
	waiting = NULL;
	if (key == 27) return true; // Esc cancels
	Options& o = minecraft->options;
	KeyMapping* target = o.keyMappings[b->index];
	// the key is already used by another control: swap the two
	for (int i = 0; i < Options::NUM_REMAPPABLE_KEYS; ++i) {
		if (i != b->index && o.keyMappings[i]->key == key) {
			o.keyMappings[i]->key = target->key;
			break;
		}
	}
	target->key = key;
	o.save();
	return true;
}

namespace {
void actReset(Minecraft* mc) { mc->options.resetKeys(); mc->options.save(); }

class ResetButton: public GuiElement
{
public:
	ResetButton(int w, int h) : GuiElement(true, true, 0, 0, w, h) {}
	virtual void render(Minecraft* minecraft, int xm, int ym) {
		minecraft->textures->loadAndBindTexture("gui/touchgui.png");
		if (pointInside(xm, ym)) glColor4f2(0.8f, 0.8f, 1.0f, 1); else glColor4f2(1, 1, 1, 1);
		blit(x, y, 66, 0, width, height, 66, 26);
		glColor4f2(1, 1, 1, 1);
		std::string t = I18n::get("keys.reset");
		minecraft->font->draw(t, (float)(x + (width - minecraft->font->width(t)) / 2), (float)y + (height - 8) / 2, 0xffffffff, false);
	}
	virtual void mouseClicked(Minecraft* minecraft, int mx, int my, int buttonNum) {
		if (buttonNum == MouseAction::ACTION_LEFT && pointInside(mx, my)) { KeyBindButton::waiting = NULL; actReset(minecraft); }
	}
};
}

KeysPane::KeysPane(Minecraft* minecraft)
{
	OptionsGroup& group = createOptionsGroup("keys.title");
	// order = Options::keyMappings: forward, left, back, right, jump, sneak, drop, inventory, chat
	static const char* labels[Options::NUM_REMAPPABLE_KEYS] = {
		"keys.forward", "keys.left", "keys.back", "keys.right", "keys.jump", "keys.sneak", "keys.drop", "keys.inventory", "keys.chat"
	};
	// show them in a natural order
	static const int order[Options::NUM_REMAPPABLE_KEYS] = { 0, 2, 1, 3, 4, 5, 6, 7, 8 };
	for (int n = 0; n < Options::NUM_REMAPPABLE_KEYS; ++n) {
		int i = order[n];
		group.addChild(new OptionsItem(I18n::get(labels[i]), new KeyBindButton(i, 90, 12)));
	}
	group.addChild(new OptionsItem("", new ResetButton(90, 12)));
}
