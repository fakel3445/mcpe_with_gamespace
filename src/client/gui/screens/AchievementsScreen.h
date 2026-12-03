#ifndef NET_MINECRAFT_CLIENT_GUI__AchievementsScreen_H__
#define NET_MINECRAFT_CLIENT_GUI__AchievementsScreen_H__

#include "../Screen.h"

class Button;

class AchievementsScreen: public Screen
{
	typedef Screen super;
public:
	AchievementsScreen();
	~AchievementsScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
protected:
	void buttonClicked(Button* button);
private:
	Button* bBack;
	Button* bPrev;
	Button* bNext;
	int page;
};

#endif
