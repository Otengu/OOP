#ifndef WARRIOR_H
#define WARRIOR_H

#include "creature.h"

typedef struct Warrior {
	Creature base;
} Warrior;

Creature* Warrior_new(const char* name);

#endif