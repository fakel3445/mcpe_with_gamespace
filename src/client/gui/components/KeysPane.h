#ifndef NET_MINECRAFT_CLIENT_GUI_COMPONENTS__KeysPane_H__
#define NET_MINECRAFT_CLIENT_GUI_COMPONENTS__KeysPane_H__

#include "OptionsPane.h"
#include "GuiElement.h"

class Minecraft;

/** One button per control; click it, then press the new key */
class KeyBindButton: public GuiElement
{
public:
	KeyBindButton(int index, int w, int h);
	virtual void render(Minecraft* minecraft, int xm, int ym);
	virtual void mouseClicked(Minecraft* minecraft, int x, int y, int buttonNum);

	// The button that currently waits for a key (or NULL)
	static KeyBindButton* waiting;
	// Called by the options screen for every key press; returns true when it was used
	static bool handleKey(Minecraft* minecraft, int key);
private:
	int index;
};

/** The "Keys" tab of the settings */
class KeysPane: public OptionsPane
{
public:
	KeysPane(Minecraft* minecraft);
};

#endif
