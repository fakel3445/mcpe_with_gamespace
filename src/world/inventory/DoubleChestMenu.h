#ifndef NET_MINECRAFT_WORLD_INVENTORY__DoubleChestMenu_H__
#define NET_MINECRAFT_WORLD_INVENTORY__DoubleChestMenu_H__

#include "ContainerMenu.h"
#include "../Container.h"
#include "../level/tile/entity/ChestTileEntity.h"

/** Two chest halves seen as one container of 54 slots (first half = slots 0..26, second = 27..53). */
class CompoundChestContainer: public Container
{
public:
	CompoundChestContainer(ChestTileEntity* a, ChestTileEntity* b)
	:	Container(ContainerType::CONTAINER), a(a), b(b) {}

	ItemInstance* getItem(int slot)                  { int n = a->getContainerSize(); return slot < n ? a->getItem(slot) : b->getItem(slot - n); }
	void setItem(int slot, ItemInstance* item)       { int n = a->getContainerSize(); if (slot < n) a->setItem(slot, item); else b->setItem(slot - n, item); }
	ItemInstance removeItem(int slot, int count)     { int n = a->getContainerSize(); return slot < n ? a->removeItem(slot, count) : b->removeItem(slot - n, count); }
	std::string getName() const                      { return "Large chest"; }
	int getContainerSize() const                     { return a->getContainerSize() + b->getContainerSize(); }
	int getMaxStackSize() const                      { return a->getMaxStackSize(); }
	bool stillValid(Player* player)                  { return a->stillValid(player) && b->stillValid(player); }
	void startOpen()                                 { a->startOpen(); b->startOpen(); }
	void stopOpen()                                  { a->stopOpen(); b->stopOpen(); }

	ChestTileEntity* a;
	ChestTileEntity* b;
};

class DoubleChestMenu: public ContainerMenu
{
public:
	DoubleChestMenu(ChestTileEntity* a, ChestTileEntity* b)
	:	ContainerMenu(new CompoundChestContainer(a, b), a->runningId),
		compound(static_cast<CompoundChestContainer*>(container)),
		secondId(b->runningId) {}
	virtual ~DoubleChestMenu() { delete compound; }

	// closes when either half is broken
	virtual bool tileEntityDestroyedIsInvalid(int id) { return id == tileEntityId || id == secondId; }

private:
	CompoundChestContainer* compound;
	int secondId;
};

#endif /*NET_MINECRAFT_WORLD_INVENTORY__DoubleChestMenu_H__*/
