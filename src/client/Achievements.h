#ifndef NET_MINECRAFT_CLIENT__Achievements_H__
#define NET_MINECRAFT_CLIENT__Achievements_H__

#include <string>

class Minecraft;
class ItemInstance;
class Entity;

/** Achievements of this PC (saved in games/com.mojang/achievements.txt, mirrored to the Gamespace site). */
class Achievements
{
public:
	static const int COUNT = 36;
	static void init(Minecraft* mc);
	static void check();                    // looks at Stats; call about once a second while playing
	static void unlock(const char* id);     // for event based ones ("chest", "bigchest")
	static int  count();                    // how many are unlocked
	static const char* id(int i);
	static bool has(int i);
	static unsigned int when(int i);        // unix time or 0
	// events
	static void onCraft(const ItemInstance& result);        // something was crafted by the local player
	static void onKill(Entity* victim, Entity* killer, bool byArrow);     // killer is already resolved from an arrow to its shooter
	static void onItemTaken(Entity* thrower, Entity* picker, int itemId); // thrown item picked up by someone else
	static const int EVENT_DIAMOND_GIFT = 100; // EntityEventPacket id: "your thrown diamond was picked up"
	static const int EVENT_ACH_BASE = 120;     // EntityEventPacket id 120+index: "unlock achievement #index" (host -> guest)
	static void grantTo(Entity* who, const char* id);   // unlock for the local player, or tell the guest's game
	static void unlockEvent(int eventId);
	static void blockedHit(Entity* who);                   // a sword blocked a hit
	static void onReactor(bool lit, Entity* who = 0);                       // nether reactor lit / burnt out
	static std::string ids();               // "a,b,c" of unlocked ones, for the server
};

#endif
