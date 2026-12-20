#include <stdio.h>
#include <stdlib.h>
#include "warrior.h"

#define CRUSH_DAMAGE 18
#define STANCE_GUARD 50

static int warrior_can_use(const Creature* self, Action action, int round)
{
    return Creature_is_ready(self, action, round);
}

static void warrior_act(Creature* self, Move* move, int round)
{
    Creature* target = move->target;
    int crit, dealt;

    if (move->action == ACT_SKILL1) {
        self->guard = STANCE_GUARD;
        self->action_uses[ACT_SKILL1]++;
        Creature_start_cooldown(self, ACT_SKILL1, round);
        snprintf(self->last_action, LAST_ACTION_LEN, "%s встаёт в защитную стойку", self->name);
        return;
    }
    if (move->action == ACT_SKILL2) {
        self->action_uses[ACT_SKILL2]++;
        dealt = Creature_strike(self, target, CRUSH_DAMAGE, DMG_PHYSICAL, &crit);
        move->amount = dealt;
        Creature_start_cooldown(self, ACT_SKILL2, round);
        snprintf(self->last_action, LAST_ACTION_LEN, "%s сокрушает %s: -%d%s",
            self->name, target->name, dealt, crit ? " (крит!)" : "");
        return;
    }
    self->action_uses[ACT_ATTACK]++;
    dealt = Creature_strike(self, target, self->base_damage, DMG_PHYSICAL, &crit);
    move->amount = dealt;
    snprintf(self->last_action, LAST_ACTION_LEN, "%s бьёт мечом %s: -%d%s",
        self->name, target->name, dealt, crit ? " (крит!)" : "");
}

static void warrior_restore(Creature* self)
{
    (void)self;  
}

static void warrior_describe(const Creature* self, char* buf, size_t size)
{
    snprintf(buf, size, "ФЗ %d%% МС %d%%", self->phys_def, self->magic_res);
}

static void warrior_destroy(Creature* self)
{
    if (self == NULL) return;
    Creature_release(self);
    free(self);
}

static int warrior_estimate_damage(
    const Creature* self,
    Action action,
    const Creature* target,
    DamageType* type)
{
    (void)target;

    *type = DMG_PHYSICAL;

    if (action == ACT_ATTACK)
        return self->base_damage;

    if (action == ACT_SKILL2)
        return CRUSH_DAMAGE;

    return 0;
}

static const CreatureVTable WARRIOR_VT = {
    "Воин", "\x1b[96m",
    { "Удар мечом", "Защитная стойка", "Сокрушительный удар" },
    { TARGET_ENEMY, TARGET_SELF, TARGET_ENEMY },
    warrior_can_use, warrior_estimate_damage, warrior_act, Creature_default_take_damage,
    warrior_describe, warrior_restore, warrior_destroy
};

Creature* Warrior_new(const char* name)
{
    Warrior* w = (Warrior*)malloc(sizeof(Warrior));
    if (w == NULL) return NULL;
    Creature_init(&w->base, &WARRIOR_VT, name, 120, 13, 20, 5, 10);
    return &w->base;
}