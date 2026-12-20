#ifndef MAGE_H
#define MAGE_H

#include "creature.h"

typedef struct Mage {
	Creature base;
	int mana;
	int max_mana;
	int mana_spent;
} Mage;

Creature* Mage_new(const char* name);

#endif