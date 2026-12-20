#include <stdio.h>
#include <stdlib.h>
#include "archer.h"

#define PRECISE_DAMAGE 16
#define DOUBLE_DAMAGE 8
#define SKILL_ARROWS 2

static int archer_can_use(const Creature* self, Action action, int round)
{
	const Archer* a = (const Archer*)self;
	if (action == ACT_ATTACK) return 1;
	return a->arrows >= SKILL_ARROWS && Creature_is_ready(self, action, round);
}

static void archer_act(Creature* self, Move* move, int round)
{
	Archer* a = (Archer*)self;
	Creature* target = move->target;
	Creature* second = move->target2;
	int crit, crit2, dealt, dealt2;

	if (move->action == ACT_SKILL1) {
		a->arrows -= SKILL_ARROWS;
		a->arrows_spent += SKILL_ARROWS;
		self->action_uses[ACT_SKILL1]++;
		Creature_start_cooldown(self, ACT_SKILL1, round);
		dealt = Creature_strike(self, target, PRECISE_DAMAGE, DMG_PHYSICAL, &crit);
		move->amount = dealt;
		snprintf(self->last_action, LAST_ACTION_LEN, "%s точно стреляет в %s: -%d%s",
			self->name, target->name, dealt, crit ? " (крит!)" : "");
	}
	else if (move->action == ACT_SKILL2) {
		a->arrows -= SKILL_ARROWS;
		a->arrows_spent += SKILL_ARROWS;
		self->action_uses[ACT_SKILL2]++;
		Creature_start_cooldown(self, ACT_SKILL2, round);
		dealt = Creature_strike(self, target, DOUBLE_DAMAGE, DMG_PHYSICAL, &crit);
		move->amount = dealt;
		if (Creature_is_alive(second)) {
			dealt2 = Creature_strike(self, second, DOUBLE_DAMAGE, DMG_PHYSICAL, &crit2);
			move->amount2 = dealt2;
			snprintf(self->last_action, LAST_ACTION_LEN, "%s, двойной выстрел: %s -%d%s, %s -%d%s",
				self->name, target->name, dealt, crit ? " (крит!)" : "",
				second->name, dealt2, crit2 ? " (крит!)" : "");
		}
		else {
			move->target2 = NULL;
			snprintf(self->last_action, LAST_ACTION_LEN, "%s, двойной выстрел: %s -%d%s",
				self->name, target->name, dealt, crit ? " (крит!)" : "");
		}
	}
	else if (a->arrows > 0) {
		a->arrows--;
		a->arrows_spent += 1;
		self->action_uses[ACT_ATTACK]++;
		dealt = Creature_strike(self, target, self->base_damage, DMG_PHYSICAL, &crit);
		move->amount = dealt;
		snprintf(self->last_action, LAST_ACTION_LEN, "%s стреляет в %s: -%d%s",
			self->name, target->name, dealt, crit ? " (крит!)" : "");
	}
	else {
		self->action_uses[ACT_ATTACK]++;
		dealt = Creature_hit(self, target, 1, DMG_PHYSICAL);
		move->amount = dealt;
		snprintf(self->last_action, LAST_ACTION_LEN, "%s (стрелы закончились) бьет кинжалом %s: -%d",
			self->name, target->name, dealt);
	}
}

static void archer_restore(Creature* self)
{
	Archer* a = (Archer*)self;
	a->arrows += (a->max_arrows * 25 + 99) / 100;
	if (a->arrows > a->max_arrows) a->arrows = a->max_arrows;
}

static void archer_describe(const Creature* self, char* buf, size_t size)
{
	const Archer* a = (const Archer*)self;
	snprintf(buf, size, "стрел %d/%d крит %d%%", a->arrows, a->max_arrows, self->crit_chance);
}

static void archer_destroy(Creature* self)
{
	if (self == NULL) return;
	Creature_release(self);
	free(self);
}

static int archer_estimate_damage(
	const Creature* self,
	Action action,
	const Creature* target,
	DamageType* type)
{
	const Archer* a = (const Archer*)self;
	(void)target;

	*type = DMG_PHYSICAL;

	if (action == ACT_ATTACK)
		return a->arrows > 0 ? self->base_damage : 1;

	if (action == ACT_SKILL1)
		return PRECISE_DAMAGE;

	if (action == ACT_SKILL2)
		return DOUBLE_DAMAGE;

	return 0;
}

static const CreatureVTable ARCHER_VT = {
	"Лучник", "\x1b[93m",
	{ "Выстрел", "Точный выстрел", "Двойной выстрел" },
	{ TARGET_ENEMY, TARGET_ENEMY, TARGET_TWO_ENEMIES },
	archer_can_use, archer_estimate_damage, archer_act, Creature_default_take_damage,
	archer_describe, archer_restore, archer_destroy
};

Creature* Archer_new(const char* name)
{
	Archer* a = (Archer*)malloc(sizeof(Archer));
	if (a == NULL) return NULL;
	Creature_init(&a->base, &ARCHER_VT, name, 120, 13, 10, 0, 25);
	a->max_arrows = 16;
	a->arrows = a->max_arrows;
	a->arrows_spent = 0;
	return &a->base;
}