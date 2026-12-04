#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE__MobSpawnerTile_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE__MobSpawnerTile_H__

#include "EntityTile.h"

// data: 0 = empty, 1..8 = what it spawns (see MobSpawnerTileEntity::mobTypeFor)
class MobSpawnerTile: public EntityTile
{
	typedef EntityTile super;
public:
	MobSpawnerTile(int id, int tex);

	TileEntity* newTileEntity();
	bool use(Level* level, int x, int y, int z, Player* player);
	bool isSolidRender() { return false; }
	int getRenderLayer() { return Tile::RENDERLAYER_ALPHATEST; }
	int getResource(int data, Random* random) { return 0; }
	int getResourceCount(Random* random) { return 0; }
};

#endif
