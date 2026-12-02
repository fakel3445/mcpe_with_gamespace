#include "ChestTile.h"
#include "entity/ChestTileEntity.h"
#include "../Level.h"
#include "../material/Material.h"
#include "../../Facing.h"
#include "../../entity/item/ItemEntity.h"

ChestTile::ChestTile( int id )
:	super(id, Material::wood)
{
	tex = 10 + 16;
	const float m = 0.025f;
	setShape(m, 0, m, 1-m, 1-m-m, 1-m);
}

bool ChestTile::isSolidRender()
{
	return false;
}

bool ChestTile::isCubeShaped()
{
	return false;
}

int ChestTile::getRenderShape()
{
	return super::getRenderShape();
	//return Tile::SHAPE_ENTITYTILE_ANIMATED;
}

void ChestTile::onPlace( Level* level, int x, int y, int z )
{
	super::onPlace(level, x, y, z);
	recalcLockDir(level, x, y, z);

	//@fullchest
	//int n = level->getTile(x, y, z - 1); // face = 2
	//int s = level->getTile(x, y, z + 1); // face = 3
	//int w = level->getTile(x - 1, y, z); // face = 4
	//int e = level->getTile(x + 1, y, z); // face = 5
	//if (n == id) recalcLockDir(level, x, y, z - 1);
	//if (s == id) recalcLockDir(level, x, y, z + 1);
	//if (w == id) recalcLockDir(level, x - 1, y, z);
	//if (e == id) recalcLockDir(level, x + 1, y, z);
}

void ChestTile::setPlacedBy( Level* level, int x, int y, int z, Mob* by )
{
	int n = level->getTile(x, y, z - 1); // face = 2
	int s = level->getTile(x, y, z + 1); // face = 3
	int w = level->getTile(x - 1, y, z); // face = 4
	int e = level->getTile(x + 1, y, z); // face = 5

	int facing = 0;
	int dir = (Mth::floor(by->yRot * 4 / (360) + 0.5f)) & 3;

	if (dir == 0) facing = Facing::NORTH;
	if (dir == 1) facing = Facing::EAST;
	if (dir == 2) facing = Facing::SOUTH;
	if (dir == 3) facing = Facing::WEST;

	const int cnt = (n == id) + (s == id) + (w == id) + (e == id);
	if (cnt == 1) {
		// both chests must look the same way, sideways to the line they stand in, to form a large chest
		const bool zAxis = (n == id || s == id);
		const int nx = x + (w == id ? -1 : (e == id ? 1 : 0));
		const int nz = z + (n == id ? -1 : (s == id ? 1 : 0));
		const bool compatible = zAxis ? (facing == Facing::WEST || facing == Facing::EAST)
		                              : (facing == Facing::NORTH || facing == Facing::SOUTH);
		if (!compatible) {
			const int nf = level->getData(nx, y, nz);
			if (zAxis) facing = (nf == Facing::WEST || nf == Facing::EAST) ? nf : (by->x < x + 0.5f ? Facing::WEST : Facing::EAST);
			else       facing = (nf == Facing::NORTH || nf == Facing::SOUTH) ? nf : (by->z < z + 0.5f ? Facing::NORTH : Facing::SOUTH);
		}
		level->setData(nx, y, nz, facing);
	}
	level->setData(x, y, z, facing);
}

bool ChestTile::getPartner( LevelSource* level, int x, int y, int z, int& dx, int& dz )
{
	if (level->getTile(x, y, z) != Tile::chest->id) return false;
	const int f = level->getData(x, y, z);
	int c[2][2];
	if (f == Facing::NORTH || f == Facing::SOUTH) { c[0][0] = -1; c[0][1] = 0; c[1][0] = 1; c[1][1] = 0; }
	else if (f == Facing::WEST || f == Facing::EAST) { c[0][0] = 0; c[0][1] = -1; c[1][0] = 0; c[1][1] = 1; }
	else return false;
	for (int i = 0; i < 2; ++i) {
		if (level->getTile(x + c[i][0], y, z + c[i][1]) == Tile::chest->id && level->getData(x + c[i][0], y, z + c[i][1]) == f) {
			dx = c[i][0]; dz = c[i][1];
			return true;
		}
	}
	return false;
}

ChestTileEntity* ChestTile::findPartnerEntity( ChestTileEntity* te )
{
	if (!te || !te->level) return NULL;
	int dx = 0, dz = 0;
	if (!getPartner(te->level, te->x, te->y, te->z, dx, dz)) return NULL;
	TileEntity* o = te->level->getTileEntity(te->x + dx, te->y, te->z + dz);
	return TileEntity::isType(o, TileEntityType::Chest) ? (ChestTileEntity*) o : NULL;
}

void ChestTile::updateShape( LevelSource* level, int x, int y, int z )
{
	const float m = 0.025f;
	float x0 = m, x1 = 1 - m, z0 = m, z1 = 1 - m;
	int dx = 0, dz = 0;
	if (getPartner(level, x, y, z, dx, dz)) { // the two halves touch
		if (dx < 0) x0 = 0;
		if (dx > 0) x1 = 1;
		if (dz < 0) z0 = 0;
		if (dz > 0) z1 = 1;
	}
	setShape(x0, 0, z0, x1, 1 - m - m, z1);
}

void ChestTile::recalcLockDir( Level* level, int x, int y, int z )
{
	if (level->isClientSide)
		return;

	int n = level->getTile(x, y, z - 1); // face = 2
	int s = level->getTile(x, y, z + 1); // face = 3
	int w = level->getTile(x - 1, y, z); // face = 4
	int e = level->getTile(x + 1, y, z); // face = 5

	// Long!
	//@fullchest
	int lockDir = 4;
	/*
	if (n == id || s == id) {
		int w2 = level->getTile(x - 1, y, n == id ? z - 1 : z + 1);
		int e2 = level->getTile(x + 1, y, n == id ? z - 1 : z + 1);

		lockDir = 5;

		int otherDir = -1;
		if (n == id) otherDir = level->getData(x, y, z - 1);
		else otherDir = level->getData(x, y, z + 1);
		if (otherDir == 4) lockDir = 4;

		if ((Tile::solid[w] || Tile::solid[w2]) && !Tile::solid[e] && !Tile::solid[e2]) lockDir = 5;
		if ((Tile::solid[e] || Tile::solid[e2]) && !Tile::solid[w] && !Tile::solid[w2]) lockDir = 4;
	} else if (w == id || e == id) {
		int n2 = level->getTile(w == id ? x - 1 : x + 1, y, z - 1);
		int s2 = level->getTile(w == id ? x - 1 : x + 1, y, z + 1);

		lockDir = 3;
		int otherDir = -1;
		if (w == id) otherDir = level->getData(x - 1, y, z);
		else otherDir = level->getData(x + 1, y, z);
		if (otherDir == 2) lockDir = 2;

		if ((Tile::solid[n] || Tile::solid[n2]) && !Tile::solid[s] && !Tile::solid[s2]) lockDir = 3;
		if ((Tile::solid[s] || Tile::solid[s2]) && !Tile::solid[n] && !Tile::solid[n2]) lockDir = 2;
	} else */ {
		lockDir = level->getData(x, y, z);
		if ((lockDir == Facing::NORTH && Tile::solid[n])
		||  (lockDir == Facing::SOUTH && Tile::solid[s])
		||  (lockDir == Facing::WEST  && Tile::solid[w])
		||  (lockDir == Facing::EAST  && Tile::solid[e])) {
			if (Tile::solid[n] && !Tile::solid[s]) lockDir = Facing::SOUTH;
			if (Tile::solid[s] && !Tile::solid[n]) lockDir = Facing::NORTH;
			if (Tile::solid[w] && !Tile::solid[e]) lockDir = Facing::EAST;
			if (Tile::solid[e] && !Tile::solid[w]) lockDir = Facing::WEST;
		}
	}

	level->setData(x, y, z, lockDir);
}

int ChestTile::getTexture( LevelSource* level, int x, int y, int z, int face )
{
	if (face == 1) return tex - 1;
	if (face == 0) return tex - 1;

	const int facing = level->getData(x, y, z);

	int dx = 0, dz = 0;
	if (getPartner(level, x, y, z, dx, dz)) {
		// the two ends of a large chest look like the side of a small one
		if ((dx != 0 && (face == 4 || face == 5)) || (dz != 0 && (face == 2 || face == 3))) return tex;

		// which way is "left" when looking at this face from outside
		int lx = 0, lz = 0;
		if (face == 2) lx = 1; else if (face == 3) lx = -1; else if (face == 4) lz = -1; else lz = 1;
		const bool partnerOnLeft = (dx == lx && dz == lz);
		const int half = partnerOnLeft ? 1 : 0;                  // 0 = left half of the picture, 1 = right half
		const int base = (face == facing) ? tex + 15 : tex + 31; // front (with the latch) / back, see terrain.png
		return base + half;
	}
	return (face == facing)? tex + 1 : tex;
}

int ChestTile::getTexture( int face )
{
	if (face == 1) return tex - 1;
	if (face == 0) return tex - 1;
	if (face == 3) return tex + 1;
	return tex;
}

bool ChestTile::mayPlace( Level* level, int x, int y, int z, unsigned char face )
{
	// A chest may be put next to ONE other chest (that makes a large chest), but only if that chest is still alone.
	static const int ox[4] = { -1, 1, 0, 0 };
	static const int oz[4] = { 0, 0, -1, 1 };
	int chestCount = 0, nx = 0, nz = 0;
	for (int i = 0; i < 4; ++i) {
		if (level->getTile(x + ox[i], y, z + oz[i]) == id) { chestCount++; nx = x + ox[i]; nz = z + oz[i]; }
	}
	if (chestCount == 0) return true;
	if (chestCount > 1) return false;
	for (int i = 0; i < 4; ++i) {
		const int cx = nx + ox[i], cz = nz + oz[i];
		if (cx == x && cz == z) continue;
		if (level->getTile(cx, y, cz) == id) return false; // the neighbour already has another chest beside it
	}
	return true;
}

void ChestTile::neighborChanged( Level* level, int x, int y, int z, int type )
{
	super::neighborChanged(level, x, y, z, type);
	recalcLockDir(level, x, y, z);
	TileEntity* te = level->getTileEntity(x, y, z);
	if (te != NULL) te->clearCache();
}

void ChestTile::onRemove( Level* level, int x, int y, int z )
{
	if (!level->isClientSide) {
		TileEntity* te = level->getTileEntity(x, y, z);
		if (te != NULL && te->type == TileEntityType::Chest) {
			Container* container = (ChestTileEntity*) te;
			for (int i = 0; i < container->getContainerSize(); i++) {
				ItemInstance* item = container->getItem(i);
				if (item != NULL) {
					float xo = random.nextFloat() * 0.8f + 0.1f;
					float yo = random.nextFloat() * 0.8f + 0.1f;
					float zo = random.nextFloat() * 0.8f + 0.1f;

					while (item->count > 0) {
						int count = random.nextInt(21) + 10;
						if (count > item->count) count = item->count;
						item->count -= count;
						ItemEntity* itemEntity = new ItemEntity(level, x + xo, y + yo, z + zo, ItemInstance(item->id, count, item->getAuxValue()));
						float pow = 0.05f;
						itemEntity->xd = (float) random.nextGaussian() * pow;
						itemEntity->yd = (float) random.nextGaussian() * pow + 0.2f;
						itemEntity->zd = (float) random.nextGaussian() * pow;
						//if (item->hasTag()) {
						//    itemEntity->item->setTag((CompoundTag*) item->getTag()->copy());
						//}
						level->addEntity(itemEntity);
					}
				}
			}
		}
	}
	super::onRemove(level, x, y, z);
}

bool ChestTile::use( Level* level, int x, int y, int z, Player* player )
{
	TileEntity* te = level->getTileEntity(x, y, z);
	if (!TileEntity::isType(te, TileEntityType::Chest))
		return true;

	ChestTileEntity* chest = (ChestTileEntity*) te;

	if (level->isSolidBlockingTile(x, y + 1, z)) return true;
	{ // a large chest cannot be opened when the other half is covered either
		int dx = 0, dz = 0;
		if (getPartner(level, x, y, z, dx, dz) && level->isSolidBlockingTile(x + dx, y + 1, z + dz)) return true;
	}

	// @fullchest
	//if (level->getTile(x - 1, y, z) == id && (level->isSolidBlockingTile(x - 1, y + 1, z))) return true;
	//if (level->getTile(x + 1, y, z) == id && (level->isSolidBlockingTile(x + 1, y + 1, z))) return true;
	//if (level->getTile(x, y, z - 1) == id && (level->isSolidBlockingTile(x, y + 1, z - 1))) return true;
	//if (level->getTile(x, y, z + 1) == id && (level->isSolidBlockingTile(x, y + 1, z + 1))) return true;

	//if (level->getTile(x - 1, y, z) == id) container = /*new*/ CompoundContainer("Large chest", (ChestTileEntity) level->getTileEntity(x - 1, y, z), container);
	//if (level->getTile(x + 1, y, z) == id) container = /*new*/ CompoundContainer("Large chest", container, (ChestTileEntity) level->getTileEntity(x + 1, y, z));
	//if (level->getTile(x, y, z - 1) == id) container = /*new*/ CompoundContainer("Large chest", (ChestTileEntity) level->getTileEntity(x, y, z - 1), container);
	//if (level->getTile(x, y, z + 1) == id) container = /*new*/ CompoundContainer("Large chest", container, (ChestTileEntity) level->getTileEntity(x, y, z + 1));

	if (level->isClientSide) {
		return true;
	}

	player->openContainer(chest);

	return true;
}

TileEntity* ChestTile::newTileEntity()
{
	return TileEntityFactory::createTileEntity(TileEntityType::Chest);
}

bool ChestTile::isFullChest( Level* level, int x, int y, int z )
{
	return false; //@fullchest
	/*
	if (level->getTile(x, y, z) != id) return false;
	if (level->getTile(x - 1, y, z) == id) return true;
	if (level->getTile(x + 1, y, z) == id) return true;
	if (level->getTile(x, y, z - 1) == id) return true;
	if (level->getTile(x, y, z + 1) == id) return true;
	return false;
	*/
}
