#ifndef NET_MINECRAFT_CLIENT_GAMESPACE__Gamespace_H__
#define NET_MINECRAFT_CLIENT_GAMESPACE__Gamespace_H__

#include <string>
#include <vector>

class Minecraft;

/**
 * Client of the "Gamespace" service (see /server/gamespace): account, world backups and sync.
 * All network work runs in a background thread; the UI only polls the state.
 * Windows only - on other platforms every call does nothing.
 */
// One world or screenshot, as seen on this PC and on the server
struct GsItem {
	int kind;                 // 0 = world, 1 = screenshot, 2 = world of the web library (download only)
	std::string id;           // world folder / screenshot file name
	bool local, remote;       // exists on this PC / on the server
	unsigned int lmtime, rmtime, size;
	std::string title, author; // kind 2: id is the public world number, title/author are shown instead
};

class Gamespace
{
public:
	static Gamespace& get();

	// Loads the saved session (user/token/auto-sync/url) from <root>/games/com.mojang/gamespace.txt
	void init(Minecraft* mc);
	// Waits (a few seconds at most) for the running task
	void shutdown();

	bool loggedIn();
	std::string user();
	bool autoSync();
	void setAutoSync(bool on);
	bool busy();
	// Localized, one line status for the settings tab
	std::string statusText();

	void login(const std::string& user, const std::string& pass);
	void registerAccount(const std::string& user, const std::string& pass);
	void logout();

	// Smart sync: newer side wins, per world
	void syncNow(Minecraft* mc);
	// Force: copy every local world to the server / every server world to this computer
	void uploadAll(Minecraft* mc);
	void downloadAll(Minecraft* mc);

	// Screenshots take part in "sync / upload all / download all" when enabled
	bool includeShots();
	void setIncludeShots(bool on);

	// Item picker: refreshItems() fills items() in the background (itemsReady() turns true),
	// transfer() uploads / downloads only the given items
	void refreshItems(Minecraft* mc, bool quiet = false);
	bool itemsReady();
	std::vector<GsItem> items();
	void transfer(Minecraft* mc, const std::vector<GsItem>& sel, bool upload);

	// Hooks for automatic sync
	void onGameStart(Minecraft* mc);
	void onLeaveGame(Minecraft* mc);
	// Called about once a minute while a world is open (site shows "playing now")
	void heartbeat(Minecraft* mc);

private:
	Gamespace() {}
};

#endif
