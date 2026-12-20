#ifndef ARCHER_H
#define ARCHER_H

#include "creature.h"

typedef struct Archer {
	Creature base;
	int arrows;
	int max_arrows;
	int arrows_spent;
}Archer;

Creature* Archer_new(const char* name);

#endif