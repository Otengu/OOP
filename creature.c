#include <stdlib.h>
#include <string.h>
#include "creature.h"
#include "strategy.h"
#include "util.h"

void Creature_init(Creature* self, const CreatureVTable* vt, const char* name,
	int hp, int base_damage, int phys_def, int magic_res, int crit_chance)
{
	self->vt = vt;
	self->name = str_dup(name);
	self->hp = hp;
	self->max_hp = hp;
	self->base_damage = base_damage;
	self->phys_def = phys_def;
	self->magic_res = magic_res;
	self->crit_chance = crit_chance;
	self->damage_dealt = 0;
	self->damage_received = 0;
	memset(self->action_uses, 0, sizeof(self->action_uses));
	self->strategy = &STRATEGY_RANDOM;
	self->team = 0;
	self->guard = 0;
	memset(self->ready_round, 0, sizeof(self->ready_round));
	self->last_action[0] = '\0';
}

void Creature_release(Creature* self)
{
	if (self == NULL) return;
	free(self->name);
	self->name = NULL;
}

int Creature_is_alive(const Creature* self)
{
	return self->hp > 0;
}

int Creature_default_take_damage(Creature* self, int dmg)
{
	if (dmg < 0) dmg = 0;
	if (dmg > self->hp) dmg = self->hp;
	self->hp -= dmg;
	return dmg;
}

int Creature_roll_crit(const Creature* self)
{
	return rand() % 100 < self->crit_chance;
}

int Creature_hit(Creature* self, Creature* target, double raw_dmg, DamageType type)
{
	int def = (type == DMG_MAGICAL) ? target->magic_res : target->phys_def;
	int dmg, dealt;

	if (def > DEFENSE_CAP) def = DEFENSE_CAP;
	if (def < 0) def = 0;

	dmg = (int)(raw_dmg * (100 - def) / 100.0 * (100 - target->guard) / 100.0 + 0.5);
	if (dmg < 1 && target->guard < 100) dmg = 1;

	dealt = target->vt->take_damage(target, dmg);
	target->damage_received += dealt;
	self->damage_dealt += dealt;
	return dealt;
}

int Creature_strike(Creature* self, Creature* target, int damage, DamageType type, int* crit)
{
	*crit = Creature_roll_crit(self);
	return Creature_hit(self, target, damage * (*crit ? CRIT_MULT : 1.0), type);
}

int Creature_is_ready(const Creature* self, Action action, int round)
{
	return round >= self->ready_round[action];
}

void Creature_start_cooldown(Creature* self, Action action, int round)
{
	self->ready_round[action] = round + COOLDOWN;
}

int Creature_is_enemy(const Creature* a, const Creature* b)
{
	return a != b && a->team != b->team;
}

const char* Creature_team_letter(int team)
{
	switch (team) {
	case 1:  return "А";
	case 2:  return "Б";
	default: return "?";
	}
}