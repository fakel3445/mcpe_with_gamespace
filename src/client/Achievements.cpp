#include "Achievements.h"
#include "Stats.h"
#include "Minecraft.h"
#include "gui/Gui.h"
#include "player/LocalPlayer.h"
#include "../world/entity/player/Inventory.h"
#include "../world/item/Item.h"
#include "../world/item/ItemInstance.h"
#include "../world/level/tile/Tile.h"
#include "../world/entity/Entity.h"
#include "../world/entity/EntityTypes.h"
#include <math.h>
#include "../network/RakNetInstance.h"
#include "../network/packet/EntityEventPacket.h"
#include "../world/entity/player/Player.h"
#include "../locale/I18n.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace {
	const char* IDS[Achievements::COUNT] = {
		"first_break", "miner", "miner2", "builder", "builder2", "hunter", "hunter2", "death",
		"walker", "walker2", "time1", "time2", "chest", "bigchest", "time3", "builder3",
		"inventory", "wood", "workbench", "pickaxe", "furnace", "pickaxe2", "iron", "hoe", "bread", "sword", "monster", "butcher", "diamond", "gift", "sniper", "nowait", "reactor_on", "reactor_off", "goodbye", "not_friends"
	};
	unsigned int g_when[Achievements::COUNT];
	std::string g_file;
	Minecraft* g_mc = NULL;

	int indexOf(const char* id) { for (int i = 0; i < Achievements::COUNT; ++i) if (!strcmp(IDS[i], id)) return i; return -1; }

	void save() {
		if (g_file.empty()) return;
		FILE* f = fopen(g_file.c_str(), "w");
		if (!f) return;
		for (int i = 0; i < Achievements::COUNT; ++i) if (g_when[i]) fprintf(f, "%s %u\n", IDS[i], g_when[i]);
		fclose(f);
	}

	void grant(int i) {
		if (i < 0 || g_when[i]) return;
		g_when[i] = (unsigned int)time(NULL);
		if (!g_when[i]) g_when[i] = 1;
		save();
		if (g_mc) g_mc->gui.addMessage(I18n::get("ach.unlocked") + " " + I18n::get(std::string("ach.") + IDS[i] + ".name"));
	}
	void need(bool cond, const char* id) { if (cond) grant(indexOf(id)); }
}

static void scanInventory();

void Achievements::init(Minecraft* mc) {
	g_mc = mc;
	memset(g_when, 0, sizeof(g_when));
	std::string root = mc->externalStoragePath.empty() ? "." : mc->externalStoragePath;
	g_file = root + "/games/com.mojang/achievements.txt";
	FILE* f = fopen(g_file.c_str(), "r");
	if (!f) return;
	char key[64]; unsigned int t;
	while (fscanf(f, "%63s %u", key, &t) == 2) { int i = indexOf(key); if (i >= 0) g_when[i] = t ? t : 1; }
	fclose(f);
}

void Achievements::check() {
	scanInventory();
	need(Stats::blocksBroken >= 1, "first_break");
	need(Stats::blocksBroken >= 100, "miner");
	need(Stats::blocksBroken >= 1000, "miner2");
	need(Stats::blocksPlaced >= 100, "builder");
	need(Stats::blocksPlaced >= 1000, "builder2");
	need(Stats::blocksPlaced >= 5000, "builder3");
	need(Stats::mobsKilled >= 1, "hunter");
	need(Stats::mobsKilled >= 50, "hunter2");
	need(Stats::deaths >= 1, "death");
	need(Stats::distanceBlocks >= 1000, "walker");
	need(Stats::distanceBlocks >= 10000, "walker2");
	need(Stats::playSeconds() >= 3600, "time1");
	need(Stats::playSeconds() >= 36000, "time2");
	need(Stats::playSeconds() >= 360000, "time3");
}

void Achievements::unlock(const char* id) { grant(indexOf(id)); }

static bool isMeat(int id) {
	return id == Item::porkChop_raw->id || id == Item::porkChop_cooked->id || id == Item::beef_raw->id
		|| id == Item::beef_cooked->id || id == Item::chicken_raw->id || id == Item::chicken_cooked->id;
}

// things that simply have to be in the inventory (logs, diamonds, iron ingots, meat)
static void scanInventory() {
	if (!g_mc || !g_mc->player || !g_mc->player->inventory) return;
	Inventory* inv = g_mc->player->inventory;
	for (int i = Inventory::MAX_SELECTION_SIZE; i < inv->getContainerSize(); ++i) {
		ItemInstance* it = inv->getItem(i);
		if (!it || it->count <= 0) continue;
		int id = it->id;
		if (id == Tile::treeTrunk->id) grant(indexOf("wood"));
		else if (id == Item::emerald->id) grant(indexOf("diamond"));   // "emerald" is the diamond in this code base
		else if (id == Item::ironIngot->id) grant(indexOf("iron"));
		else if (isMeat(id)) grant(indexOf("butcher"));
	}
}

void Achievements::onCraft(const ItemInstance& r) {
	int id = r.id;
	if (id == Tile::workBench->id) grant(indexOf("workbench"));
	else if (id == Tile::furnace->id) grant(indexOf("furnace"));
	else if (id == Item::pickAxe_wood->id) grant(indexOf("pickaxe"));
	else if (id == Item::pickAxe_stone->id || id == Item::pickAxe_iron->id || id == Item::pickAxe_gold->id || id == Item::pickAxe_emerald->id) grant(indexOf("pickaxe2"));
	else if (id == Item::hoe_wood->id || id == Item::hoe_stone->id || id == Item::hoe_iron->id || id == Item::hoe_gold->id || id == Item::hoe_emerald->id) grant(indexOf("hoe"));
	else if (id == Item::bread->id) grant(indexOf("bread"));
	else if (Player::isSwordItem(&r)) grant(indexOf("sword"));
}

// called for an arrow kill: shot from far away
static void checkSniper(Entity* victim, Entity* shooter) {
	if (!victim || !shooter || victim->getEntityTypeId() != MobTypes::Skeleton) return;
	float dx = victim->x - shooter->x, dz = victim->z - shooter->z;
	if (sqrtf(dx * dx + dz * dz) >= 25.0f) grant(indexOf("sniper"));
}

void Achievements::onKill(Entity* victim, Entity* killer, bool byArrow) {
	if (!g_mc || !victim || !killer || killer != (Entity*)g_mc->player) return;
	if (victim->getCreatureBaseType() == MobTypes::BaseEnemy) grant(indexOf("monster"));
	if (byArrow) checkSniper(victim, killer);
}

void Achievements::grantTo(Entity* who, const char* id) {
	if (!g_mc || !who) return;
	if (who == (Entity*)g_mc->player) { grant(indexOf(id)); return; }
	if (who->isPlayer() && g_mc->raknetInstance) {
		int i = indexOf(id);
		if (i < 0) return;
		EntityEventPacket packet(who->entityId, (char)(EVENT_ACH_BASE + i));
		g_mc->raknetInstance->send(((Player*)who)->owner, packet);
	}
}

void Achievements::unlockEvent(int eventId) {
	int i = eventId - EVENT_ACH_BASE;
	if (i >= 0 && i < COUNT) grant(i);
}

void Achievements::blockedHit(Entity* who) {
	if (g_mc && who == (Entity*)g_mc->player) grant(indexOf("nowait"));
}

void Achievements::onReactor(bool lit, Entity* who) {
	if (lit && g_mc && who != (Entity*)g_mc->player) return; // only the player who lit it
	grant(indexOf(lit ? "reactor_on" : "reactor_off"));
}

void Achievements::onItemTaken(Entity* thrower, Entity* picker, int itemId) {
	if (!g_mc || !thrower || !picker || thrower == picker) return;
	if (itemId != Item::emerald->id) return;
	if (thrower == (Entity*)g_mc->player) { grant(indexOf("gift")); return; }
	// thrown by a guest: tell his game (every PC keeps its own achievements)
	if (thrower->isPlayer() && g_mc->raknetInstance) {
		EntityEventPacket packet(thrower->entityId, (char)EVENT_DIAMOND_GIFT);
		g_mc->raknetInstance->send(((Player*)thrower)->owner, packet);
	}
}
int Achievements::count() { int n = 0; for (int i = 0; i < COUNT; ++i) if (g_when[i]) ++n; return n; }
const char* Achievements::id(int i) { return IDS[i]; }
bool Achievements::has(int i) { return g_when[i] != 0; }
unsigned int Achievements::when(int i) { return g_when[i]; }
std::string Achievements::ids() {
	std::string s;
	for (int i = 0; i < COUNT; ++i) if (g_when[i]) { if (!s.empty()) s += ","; s += IDS[i]; }
	return s;
}
