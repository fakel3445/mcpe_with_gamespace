#ifndef NET_MINECRAFT_WORLD_LEVEL_TILE_ENTITY__MobSpawnerTileEntity_H__
#define NET_MINECRAFT_WORLD_LEVEL_TILE_ENTITY__MobSpawnerTileEntity_H__

#include "TileEntity.h"

class ItemInstance;

class MobSpawnerTileEntity: public TileEntity
{
	typedef TileEntity super;
public:
	MobSpawnerTileEntity();

	bool shouldSave() { return true; }
	void tick();

	// 1 zombie(feather) 2 spider(string) 3 skeleton(arrow) 4 creeper(gunpowder)
	// 5 pig(raw pork) 6 chicken(raw chicken) 7 cow(raw beef) 8 sheep(white wool)
	static int kindForItem(const ItemInstance& item);
	static int mobTypeFor(int kind);
private:
	int delay;
};

#endif
