#ifndef NET_MINECRAFT_CLIENT_GUI_COMPONENTS__AboutPane_H__
#define NET_MINECRAFT_CLIENT_GUI_COMPONENTS__AboutPane_H__

#include "OptionsPane.h"

class Minecraft;

/** The "About" tab of the settings */
class AboutPane: public OptionsPane
{
public:
	AboutPane(Minecraft* minecraft);
};

#endif
