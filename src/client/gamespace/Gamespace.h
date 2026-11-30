#ifndef NET_MINECRAFT_CLIENT_GAMESPACE__Gamespace_H__
#define NET_MINECRAFT_CLIENT_GAMESPACE__Gamespace_H__

#include <string>

class Minecraft;

/**
 * Client of the "Gamespace" service (see /server/gamespace): account, world backups and sync.
 * All network work runs in a background thread; the UI only polls the state.
 * Windows only - on other platforms every call does nothing.
 */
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

	// Hooks for automatic sync
	void onGameStart(Minecraft* mc);
	void onLeaveGame(Minecraft* mc);

private:
	Gamespace() {}
};

#endif
