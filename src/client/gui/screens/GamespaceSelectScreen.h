#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__GamespaceSelectScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__GamespaceSelectScreen_H__

#include <vector>
#include "../Screen.h"
#include "../components/Button.h"
#include "../../gamespace/Gamespace.h"

/** Lists the worlds and screenshots (on this PC and on the Gamespace server) so the player can
    tick what to upload or download. */
class GamespaceSelectScreen: public Screen
{
	typedef Screen super;
public:
	GamespaceSelectScreen();

	virtual void init();
	virtual void setupPositions();
	virtual void tick();
	virtual void render(int xm, int ym, float a);
	virtual void buttonClicked(Button* button);
	virtual void mouseClicked(int x, int y, int buttonNum);
	virtual void keyPressed(int eventKey);
	virtual bool handleBackEvent(bool isDown);

private:
	void goBack();
	int rowsPerPage();
	int listTop();
	std::vector<GsItem> selected(bool forUpload);

	Touch::THeader bHeader;
	Touch::TButton bBack, bAll, bUp, bDown, bRefresh, bPrev, bNext;
	std::vector<GsItem> items;
	std::vector<char> checked;
	bool loaded;
	bool pendingRefresh;
	int page;
};

#endif
