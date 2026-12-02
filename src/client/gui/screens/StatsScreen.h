#ifndef NET_MINECRAFT_CLIENT_GUI__StatsScreen_H__
#define NET_MINECRAFT_CLIENT_GUI__StatsScreen_H__

#include "../Screen.h"

class Button;

class StatsScreen: public Screen
{
	typedef Screen super;
public:
	StatsScreen();
	~StatsScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
protected:
	void buttonClicked(Button* button);
private:
	Button* bBack;
};

#endif
