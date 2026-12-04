#ifndef NET_MINECRAFT_WORLD_ITEM__BucketItem_H__
#define NET_MINECRAFT_WORLD_ITEM__BucketItem_H__

#include "Item.h"
#include "ItemInstance.h"
#include "../level/Level.h"
#include "../Facing.h"
#include "../level/material/Material.h"
#include "../level/tile/Tile.h"
#include "../entity/player/Player.h"
#include "../phys/HitResult.h"

// Empty / water / lava / milk bucket.
// content: 0 = empty, 1 = water, 2 = lava, 3 = milk
class BucketItem: public Item
{
	typedef Item super;
public:
	static const int MILK_HEAL = 3; // 1.5 hearts

	BucketItem(int id, int content)
	:	super(id),
		content(content)
	{
		maxStackSize = 1;
	}

	bool isFood() const {
		return content == 3;
	}

	int getUseDuration(ItemInstance* itemInstance) {
		return 32;
	}

	UseAnim::UseAnimation getUseAnimation() {
		return content == 3? UseAnim::drink : UseAnim::none;
	}

	ItemInstance useTimeDepleted(ItemInstance* instance, Level* level, Player* player) {
		if (content == 3) {
			instance->id = Item::bucket_empty->id;
			instance->count = 1;
			player->heal(MILK_HEAL);
		}
		return *instance;
	}

	ItemInstance* use(ItemInstance* instance, Level* level, Player* player) {
		if (content == 3) {
			if (!player->abilities.invulnerable && player->isHurt())
				player->startUsingItem(*instance, getUseDuration(instance));
			return instance;
		}

		// look at a block, liquids included
		Vec3 from = player->getPos(1);
		Vec3 to = from + player->getViewVector(1) * 5.0f;
		HitResult hit = level->clip(from, to, content == 0);
		if (hit.type != TILE) return instance;

		if (content == 0) {
			const Material* m = level->getMaterial(hit.x, hit.y, hit.z);
			if (level->getData(hit.x, hit.y, hit.z) != 0) return instance;
			if (m == Material::water) {
				level->setTile(hit.x, hit.y, hit.z, 0);
				instance->id = Item::bucket_water->id;
			} else if (m == Material::lava) {
				level->setTile(hit.x, hit.y, hit.z, 0);
				instance->id = Item::bucket_lava->id;
			}
			return instance;
		}

		// pour it out: into the clicked block if it is replaceable, otherwise next to it
		int x = hit.x, y = hit.y, z = hit.z;
		const Material* hm = level->getMaterial(x, y, z);
		if (!(hm == Material::air || hm->isLiquid() || level->getTile(x, y, z) == Tile::topSnow->id || hm->isReplaceable())) {
			x += Facing::STEP_X[hit.f];
			y += Facing::STEP_Y[hit.f];
			z += Facing::STEP_Z[hit.f];
		}
		if (y < 0 || y >= 128) return instance;
		const Material* tm = level->getMaterial(x, y, z);
		if (!(tm == Material::air || tm->isLiquid() || tm->isReplaceable())) return instance;

		int tile = (content == 1)? Tile::water->id : Tile::lava->id;
		if (level->setTileAndData(x, y, z, tile, 0)) {
			level->playSound(x + 0.5f, y + 0.5f, z + 0.5f, content == 1? "liquid.splash" : "liquid.lavapop", 0.5f, 1.0f);
			if (!player->abilities.instabuild) instance->id = Item::bucket_empty->id;
		}
		return instance;
	}

private:
	int content;
};

#endif /*NET_MINECRAFT_WORLD_ITEM__BucketItem_H__*/
