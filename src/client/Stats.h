#ifndef NET_MINECRAFT_CLIENT__Stats_H__
#define NET_MINECRAFT_CLIENT__Stats_H__

#include <string>

class Minecraft;

/**
 * Player statistics of this PC: blocks broken / placed, mobs killed, deaths, distance walked
 * and play time. Saved in <root>/games/com.mojang/stats.txt and mirrored to the Gamespace site.
 */
class Stats
{
public:
	static unsigned int blocksBroken;
	static unsigned int blocksPlaced;
	static unsigned int mobsKilled;
	static unsigned int deaths;
	static unsigned int distanceBlocks;  // whole blocks walked
	static unsigned int playTicks;       // 20 per second, only while a world is open

	static void init(Minecraft* mc);     // loads the file
	static void save();                  // writes the file (cheap, no-op if nothing changed)
	static void tick(Minecraft* mc);     // called every game tick: play time and distance
	static void onLeaveGame();

	static unsigned int playSeconds() { return playTicks / 20; }
	// "k=v&k=v" snapshot for the server (absolute totals)
	static std::string toQuery();
	// "123 h 45 min"
	static std::string formatPlayTime();
};

#endif
