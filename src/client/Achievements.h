#ifndef NET_MINECRAFT_CLIENT__Achievements_H__
#define NET_MINECRAFT_CLIENT__Achievements_H__

#include <string>

class Minecraft;

/** Achievements of this PC (saved in games/com.mojang/achievements.txt, mirrored to the Gamespace site). */
class Achievements
{
public:
	static const int COUNT = 16;
	static void init(Minecraft* mc);
	static void check();                    // looks at Stats; call about once a second while playing
	static void unlock(const char* id);     // for event based ones ("chest", "bigchest")
	static int  count();                    // how many are unlocked
	static const char* id(int i);
	static bool has(int i);
	static unsigned int when(int i);        // unix time or 0
	static std::string ids();               // "a,b,c" of unlocked ones, for the server
};

#endif
