#ifndef STRATEGY_H
#define STRATEGY_H

#include "creature.h"

extern const Strategy STRATEGY_RANDOM;
extern const Strategy STRATEGY_HELL;
extern const Strategy STRATEGY_HUMAN;

int Strategy_is_target(const Creature* self, const Creature* cand, TargetType type);

#endif