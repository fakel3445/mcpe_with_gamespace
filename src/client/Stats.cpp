#include "Stats.h"
#include "Minecraft.h"
#include "Achievements.h"
#include "gamespace/Gamespace.h"
#include "../locale/I18n.h"
#include "player/LocalPlayer.h"
#include "../world/level/Level.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

unsigned int Stats::blocksBroken = 0;
unsigned int Stats::blocksPlaced = 0;
unsigned int Stats::mobsKilled = 0;
unsigned int Stats::deaths = 0;
unsigned int Stats::distanceBlocks = 0;
unsigned int Stats::playTicks = 0;

namespace {
	std::string g_file;
	bool g_dirty = false;
	int g_saveCounter = 0;
	int g_pingCounter = 20 * 60 - 40; // first ping 2 s after a world opens
	float g_lastX = 0, g_lastZ = 0;
	bool g_hasLast = false;
	float g_distAcc = 0;
	void* g_lastLevel = NULL;
}

void Stats::init(Minecraft* mc) {
	std::string root = mc->externalStoragePath.empty() ? "." : mc->externalStoragePath;
	g_file = root + "/games/com.mojang/stats.txt";
	FILE* f = fopen(g_file.c_str(), "r");
	if (!f) return;
	char key[64]; unsigned int v;
	while (fscanf(f, "%63s %u", key, &v) == 2) {
		std::string k = key;
		if (k == "blocksBroken") blocksBroken = v;
		else if (k == "blocksPlaced") blocksPlaced = v;
		else if (k == "mobsKilled") mobsKilled = v;
		else if (k == "deaths") deaths = v;
		else if (k == "distanceBlocks") distanceBlocks = v;
		else if (k == "playTicks") playTicks = v;
	}
	fclose(f);
}

void Stats::save() {
	if (g_file.empty()) return;
	FILE* f = fopen(g_file.c_str(), "w");
	if (!f) return;
	fprintf(f, "blocksBroken %u\nblocksPlaced %u\nmobsKilled %u\ndeaths %u\ndistanceBlocks %u\nplayTicks %u\n",
		blocksBroken, blocksPlaced, mobsKilled, deaths, distanceBlocks, playTicks);
	fclose(f);
	g_dirty = false;
}

void Stats::tick(Minecraft* mc) {
	if (!mc->level || !mc->player) { g_hasLast = false; return; }
	if (g_lastLevel != (void*)mc->level) { g_lastLevel = (void*)mc->level; g_hasLast = false; }
	if (mc->pause) return;
	++playTicks;
	if (playTicks % 20 == 0) Achievements::check();
	g_dirty = true;
	float x = mc->player->x, z = mc->player->z;
	if (g_hasLast) {
		float dx = x - g_lastX, dz = z - g_lastZ;
		float d = sqrtf(dx * dx + dz * dz);
		if (d < 8.0f) { // bigger jumps are teleports / respawns
			g_distAcc += d;
			if (g_distAcc >= 1.0f) { unsigned int whole = (unsigned int)g_distAcc; distanceBlocks += whole; g_distAcc -= whole; }
		}
	}
	g_lastX = x; g_lastZ = z; g_hasLast = true;
	if (++g_saveCounter >= 20 * 30) { g_saveCounter = 0; save(); }
	if (++g_pingCounter >= 20 * 60) { g_pingCounter = 0; Gamespace::get().heartbeat(mc); }
}

void Stats::onLeaveGame() {
	g_hasLast = false;
	g_lastLevel = NULL;
	save();
}

static std::string num(unsigned int v) { char b[16]; sprintf(b, "%u", v); return b; }

std::string Stats::toQuery() {
	return "blocks_broken=" + num(blocksBroken) + "&blocks_placed=" + num(blocksPlaced) +
		"&mobs_killed=" + num(mobsKilled) + "&deaths=" + num(deaths) +
		"&distance=" + num(distanceBlocks) + "&play_seconds=" + num(playSeconds());
}

std::string Stats::formatPlayTime() {
	unsigned int s = playSeconds();
	unsigned int h = s / 3600, m = (s / 60) % 60;
	return num(h) + " " + I18n::get("stats.hours") + " " + num(m) + " " + I18n::get("stats.minutes");
}
