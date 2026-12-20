#include <stdio.h>
#include <stdlib.h>
#include "mage.h"

#define MAGIC_COST 3
#define HEAL_COST 6
#define HEAL_AMOUNT 16
#define SHIELD_COST 3
#define SHIELD_GUARD 90

static int mage_can_use(const Creature* self, Action action, int round)
{
	const Mage* m = (const Mage*)self;
	if (action == ACT_SKILL1) return m->mana >= HEAL_COST;
	if (action == ACT_SKILL2) return m->mana >= SHIELD_COST && Creature_is_ready(self, action, round);
	return 1;
}

static void mage_act(Creature* self, Move* move, int round)
{
	Mage* m = (Mage*)self;
	Creature* target = move->target;
	int crit, dealt;

	if (move->action == ACT_SKILL1) {
		int healed = target->max_hp - target->hp;
		if (healed > HEAL_AMOUNT) healed = HEAL_AMOUNT;
		target->hp += healed;
		move->amount = healed;
		m->mana -= HEAL_COST;
		m->mana_spent += HEAL_COST;
		self->action_uses[ACT_SKILL1]++;
		snprintf(self->last_action, LAST_ACTION_LEN, "%s лечит %s: +%d",
			self->name, target == self ? "себя" : target->name, healed);
	}
	
	else if (move->action == ACT_SKILL2) {
		if (target == NULL || !Creature_is_alive(target) ||
			target->team != self->team) {
			return;
		}

		target->guard = SHIELD_GUARD;
		m->mana -= SHIELD_COST;
		m->mana_spent += SHIELD_COST;
		self->action_uses[ACT_SKILL2]++;

		Creature_start_cooldown(self, ACT_SKILL2, round);

		snprintf(self->last_action, LAST_ACTION_LEN,
			"%s защищает магическим щитом %s",
			self->name, target->name);
	}
	else if (m->mana >= MAGIC_COST) {
		m->mana -= MAGIC_COST;
		m->mana_spent += MAGIC_COST;
		self->action_uses[ACT_ATTACK]++;
		dealt = Creature_strike(self, target, self->base_damage, DMG_MAGICAL, &crit);
		move->amount = dealt;
		snprintf(self->last_action, LAST_ACTION_LEN, "%s кидает огненный шар в %s: -%d%s",
			self->name, target->name, dealt, crit ? " (крит!)" : "");
	}
	else {
		self->action_uses[ACT_ATTACK]++;
		dealt = Creature_hit(self, target, 1, DMG_PHYSICAL);
		move->amount = dealt;
		snprintf(self->last_action, LAST_ACTION_LEN, "%s (мана закончилась) бьет посохом %s: -%d",
			self->name, target->name, dealt);
	}
}

static void mage_restore(Creature* self)
{
	Mage* m = (Mage*)self;
	m->mana += (m->max_mana * 25 + 99) / 100;
	if (m->mana > m->max_mana) m->mana = m->max_mana;
}

static void mage_describe(const Creature* self, char* buf, size_t size)
{
	const Mage* m = (const Mage*)self;
	snprintf(buf, size, "мана %d/%d МС %d%%", m->mana, m->max_mana, self->magic_res);
}

static void mage_destroy(Creature* self)
{
	if (self == NULL) return;
	Creature_release(self);
	free(self);
}

static int mage_estimate_damage(
	const Creature* self,
	Action action,
	const Creature* target,
	DamageType* type)
{
	const Mage* m = (const Mage*)self;
	(void)target;

	if (action != ACT_ATTACK)
		return 0;

	if (m->mana >= MAGIC_COST) {
		*type = DMG_MAGICAL;
		return self->base_damage;
	}

	*type = DMG_PHYSICAL;
	return 1;
}

static const CreatureVTable MAGE_VT = {
	"Маг", "\x1b[95m",
	{ "Огненный шар", "Исцеление", "Магический щит" },
	{ TARGET_ENEMY, TARGET_ALLY, TARGET_ALLY_ANY },
	mage_can_use, mage_estimate_damage, mage_act, Creature_default_take_damage,
	mage_describe, mage_restore, mage_destroy
};

Creature* Mage_new(const char* name)
{
	Mage* m = (Mage*)malloc(sizeof(Mage));
	if (m == NULL) return NULL;
	Creature_init(&m->base, &MAGE_VT, name, 120, 18, 5, 20, 5);
	m->max_mana = 30;
	m->mana = m->max_mana;
	m->mana_spent = 0;
	return &m->base;
}