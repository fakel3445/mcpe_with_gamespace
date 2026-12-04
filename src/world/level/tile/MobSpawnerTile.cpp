#include "MobSpawnerTile.h"
#include "entity/MobSpawnerTileEntity.h"
#include "../Level.h"
#include "../material/Material.h"
#include "../../entity/player/Player.h"
#include "../../entity/player/Inventory.h"
#include "../../item/ItemInstance.h"
#include "../../item/Item.h"

MobSpawnerTile::MobSpawnerTile(int id, int tex)
:	super(id, tex, Material::metal)
{
}

TileEntity* MobSpawnerTile::newTileEntity() {
	return TileEntityFactory::createTileEntity(TileEntityType::MobSpawner);
}

bool MobSpawnerTile::use(Level* level, int x, int y, int z, Player* player) {
	ItemInstance* item = player->inventory->getSelected();
	if (!item) return false;
	int kind = MobSpawnerTileEntity::kindForItem(*item);
	if (kind == 0) return false;
	if (level->isClientSide) return true; // the host does the work
	level->setData(x, y, z, kind);
	if (!player->abilities.instabuild) {
		if (--item->count <= 0) player->inventory->clearSlot(player->inventory->selected);
	}
	return true;
}
