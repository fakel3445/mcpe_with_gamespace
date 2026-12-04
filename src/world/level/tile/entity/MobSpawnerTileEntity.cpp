#include "MobSpawnerTileEntity.h"
#include "../../Level.h"
#include "../../MobSpawner.h"
#include "../../../entity/Mob.h"
#include "../../../entity/MobFactory.h"
#include "../../../entity/EntityTypes.h"
#include "../../../entity/player/Player.h"
#include "../../../item/Item.h"
#include "../../../item/ItemInstance.h"
#include "../../../phys/AABB.h"
#include <vector>
#include <math.h>

MobSpawnerTileEntity::MobSpawnerTileEntity()
:	super(TileEntityType::MobSpawner),
	delay(20)
{
}

int MobSpawnerTileEntity::kindForItem(const ItemInstance& i) {
	if (i.id == Item::feather->id) return 1;
	if (i.id == Item::string->id) return 2;
	if (i.id == Item::arrow->id) return 3;
	if (i.id == Item::sulphur->id) return 4;
	if (i.id == Item::porkChop_raw->id) return 5;
	if (i.id == Item::chicken_raw->id) return 6;
	if (i.id == Item::beef_raw->id) return 7;
	if (i.id == Tile::cloth->id && i.getAuxValue() == 0) return 8;
	return 0;
}

int MobSpawnerTileEntity::mobTypeFor(int kind) {
	switch (kind) {
	case 1: return MobTypes::Zombie;
	case 2: return MobTypes::Spider;
	case 3: return MobTypes::Skeleton;
	case 4: return MobTypes::Creeper;
	case 5: return MobTypes::Pig;
	case 6: return MobTypes::Chicken;
	case 7: return MobTypes::Cow;
	case 8: return MobTypes::Sheep;
	}
	return 0;
}

void MobSpawnerTileEntity::tick() {
	if (!level || level->isClientSide) return;
	if (--delay > 0) return;
	delay = 200 + level->random.nextInt(600);

	int kind = level->getData(x, y, z);
	int type = mobTypeFor(kind);
	if (!type) return;
	if (level->getTile(x, y, z) != Tile::mobSpawner->id) return;

	// only when somebody is around
	Player* nearby = level->getNearestPlayer(x + 0.5f, y + 0.5f, z + 0.5f, 16);
	if (!nearby) return;

	// not too many of them already
	int same = 0;
	AABB area((float)(x - 8), (float)(y - 4), (float)(z - 8), (float)(x + 9), (float)(y + 5), (float)(z + 9));
	const EntityList& list = level->getEntities(NULL, area);
	for (unsigned int i = 0; i < list.size(); ++i)
		if (list[i]->isMob() && list[i]->getEntityTypeId() == type) ++same;
	if (same >= 6) return;

	int count = 1 + level->random.nextInt(3);
	for (int n = 0; n < count; ++n) {
		Mob* mob = MobFactory::CreateMob(type, level);
		if (!mob) return;
		float xx = x + 0.5f + (level->random.nextFloat() - level->random.nextFloat()) * 4.0f;
		float yy = (float)(y + level->random.nextInt(3) - 1);
		float zz = z + 0.5f + (level->random.nextFloat() - level->random.nextFloat()) * 4.0f;
		mob->moveTo(xx, yy, zz, level->random.nextFloat() * 360.0f, 0);
		if (level->getCubes(mob, mob->bb).empty() && !level->containsAnyLiquid(mob->bb)) {
			MobSpawner::addMob(level, mob, xx, yy, zz, level->random.nextFloat() * 360.0f, 0, true);
		} else {
			delete mob;
		}
	}
}
