#ifndef NET_MINECRAFT_CLIENT_GUI_COMPONENTS__GamespacePane_H__
#define NET_MINECRAFT_CLIENT_GUI_COMPONENTS__GamespacePane_H__

#include <string>
#include "OptionsPane.h"

class OptionsItem;
class TextField;

/** The "Gamespace" tab of the settings: account, backups and sync of worlds */
class GamespacePane: public OptionsPane
{
	typedef OptionsPane super;
public:
	GamespacePane(Minecraft* minecraft);
	virtual void tick(Minecraft* minecraft);

	std::string name, password;
	Minecraft* mc;
	// rows that depend on the sign-in state
	OptionsItem *rowName, *rowPass, *rowSignIn, *rowRegister, *rowNick, *rowAuto, *rowSync, *rowShots, *rowPick;
private:
	bool lastSignedIn;
	bool layoutDone;
	void applyVisibility(bool signedIn);
};

#endif
