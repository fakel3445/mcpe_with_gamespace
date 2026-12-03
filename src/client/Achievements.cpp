#include "Achievements.h"
#include "Stats.h"
#include "Minecraft.h"
#include "gui/Gui.h"
#include "../locale/I18n.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

namespace {
	const char* IDS[Achievements::COUNT] = {
		"first_break", "miner", "miner2", "builder", "builder2", "hunter", "hunter2", "death",
		"walker", "walker2", "time1", "time2", "chest", "bigchest", "time3", "builder3"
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
int Achievements::count() { int n = 0; for (int i = 0; i < COUNT; ++i) if (g_when[i]) ++n; return n; }
const char* Achievements::id(int i) { return IDS[i]; }
bool Achievements::has(int i) { return g_when[i] != 0; }
unsigned int Achievements::when(int i) { return g_when[i]; }
std::string Achievements::ids() {
	std::string s;
	for (int i = 0; i < COUNT; ++i) if (g_when[i]) { if (!s.empty()) s += ","; s += IDS[i]; }
	return s;
}
