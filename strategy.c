#include <stdlib.h>
#include "strategy.h"
#include "arena.h"

int Strategy_is_target(const Creature* self, const Creature* cand, TargetType type)
{
    if (!Creature_is_alive(cand)) return 0;
    if (type == TARGET_SELF) return cand == self;
    if (type == TARGET_ALLY_ANY) return !Creature_is_enemy(self, cand);
    if (type == TARGET_ALLY) return !Creature_is_enemy(self, cand) && cand->hp < cand->max_hp;
    return Creature_is_enemy(self, cand);
}

static Creature* random_enemy(const struct Arena* arena, const Creature* self)
{
    int i, n = 0, k;
    for (i = 0; i < arena->count; i++) {
        if (Strategy_is_target(self, arena->fighters[i], TARGET_ENEMY)) n++;
    }
    if (n == 0) return NULL;

    k = rand() % n;
    for (i = 0; i < arena->count; i++) {
        if (Strategy_is_target(self, arena->fighters[i], TARGET_ENEMY)) {
            if (k == 0) return arena->fighters[i];
            k--;
        }
    }
    return NULL;
}

static Creature* wounded_ally(const struct Arena* arena,
    const Creature* self, int percent)
{
    Creature* best = NULL;
    int i;

    for (i = 0; i < arena->count; i++) {
        Creature* f = arena->fighters[i];

        if (Strategy_is_target(self, f, TARGET_ALLY) &&
            f->hp * 100 <= f->max_hp * percent &&
            (best == NULL || f->hp < best->hp)) {
            best = f;
        }
    }

    return best;
}

static Creature* ally_needing_shield(const struct Arena* arena,
    const Creature* self)
{
    Creature* best = NULL;
    int i;

    for (i = 0; i < arena->count; i++) {
        Creature* f = arena->fighters[i];

        if (Strategy_is_target(self, f, TARGET_ALLY_ANY) &&
            f->hp * 2 <= f->max_hp &&
            f->guard <= 0 &&
            (best == NULL || f->hp < best->hp)) {
            best = f;
        }
    }

    return best;
}

static Creature* hell_wounded_ally(
    const struct Arena* arena,
    const Creature* self,
    int percent)
{
    Creature* best = NULL;
    int i;

    for (i = 0; i < arena->count; i++) {
        Creature* f = arena->fighters[i];

        if (!Strategy_is_target(self, f, TARGET_ALLY))
            continue;

        
        if (!arena->team_mode && f != self)
            continue;

        if (f->hp * 100 <= f->max_hp * percent &&
            (best == NULL || f->hp < best->hp)) {
            best = f;
        }
    }

    return best;
}


static Creature* hell_ally_needing_shield(
    const struct Arena* arena,
    const Creature* self)
{
    Creature* best = NULL;
    int i;

    for (i = 0; i < arena->count; i++) {
        Creature* f = arena->fighters[i];

        if (!Strategy_is_target(self, f, TARGET_ALLY_ANY))
            continue;


        if (!arena->team_mode && f != self)
            continue;

        if (f->hp * 2 <= f->max_hp &&
            f->guard <= 0 &&
            (best == NULL || f->hp < best->hp)) {
            best = f;
        }
    }

    return best;
}

static int choose_random(const struct Arena* arena, Creature* self, Move* move)
{
    Action attacks[ACT_COUNT];
    int a, n = 0;

    move->target2 = NULL;

    for (a = ACT_SKILL1; a < ACT_COUNT; a++) {
        TargetType type = self->vt->targets[a];
        if (!self->vt->can_use(self, (Action)a, arena->round)) continue;

        if (type == TARGET_ALLY || type == TARGET_ALLY_ANY) {
            Creature* ally = NULL;

            if (type == TARGET_ALLY)
                ally = wounded_ally(arena, self, 70);
            else
                ally = ally_needing_shield(arena, self);

            if (ally != NULL) {
                move->action = (Action)a;
                move->target = ally;
                return 1;
            }
        }

        else if (type == TARGET_SELF) {
            if (self->hp * 2 <= self->max_hp && rand() % 4 == 0) {
                move->action = (Action)a;
                move->target = self;
                return 1;
            }
        }
        else {
            attacks[n++] = (Action)a;
        }
    }

    move->action = n > 0 ? attacks[rand() % n] : ACT_ATTACK;
    move->target = random_enemy(arena, self);
    if (move->target == NULL) return 0;
    if (self->vt->targets[move->action] == TARGET_TWO_ENEMIES) {
        move->target2 = random_enemy(arena, self);
    }
    return 1;
}

static int hell_estimate_damage(
    const Creature* self,
    Action action,
    const Creature* target
);


static int hell_threat_damage(
    const Creature* enemy,
    const Creature* target)
{
    int damage;
    int defense;
    int guard;
    DamageType type;
    double crit_multiplier;

    if (enemy->vt->estimate_damage == NULL)
        return 0;

    damage = enemy->vt->estimate_damage(
        enemy, ACT_ATTACK, target, &type
    );

    if (damage <= 1 || type != DMG_MAGICAL)
        return 0;

    defense = target->magic_res;

    if (defense < 0)
        defense = 0;
    if (defense > DEFENSE_CAP)
        defense = DEFENSE_CAP;

    guard = target->guard;

    if (guard < 0)
        guard = 0;
    if (guard > 100)
        guard = 100;
    if (guard == 100)
        return 0;

    crit_multiplier = 1.0 + enemy->crit_chance / 200.0;

    damage = (int)(
        damage * crit_multiplier *
        (100 - defense) / 100.0 *
        (100 - guard) / 100.0 + 0.5
        );

    return damage > 0 ? damage : 0;
}


static Creature* hell_best_enemy(
    const struct Arena* arena,
    const Creature* self,
    const Creature* exclude)
{
    Creature* best = NULL;
    double best_score = -1.0;
    int i, j;

    for (i = 0; i < arena->count; i++) {
        Creature* enemy = arena->fighters[i];
        double score;
        int max_damage = 0;
        int focus = 0;
        int threat_damage = 0;
        int planned = 0;
        int p;
        int a;
        if (!Strategy_is_target(self, enemy, TARGET_ENEMY))
            continue;

        if (enemy == exclude)
            continue;


        for (a = ACT_ATTACK; a < ACT_COUNT; a++) {
            int damage;

            if (self->vt->targets[a] != TARGET_ENEMY &&
                self->vt->targets[a] != TARGET_TWO_ENEMIES)
                continue;

            if (a != ACT_ATTACK &&
                !self->vt->can_use(self, (Action)a, arena->round))
                continue;

            damage = hell_estimate_damage(
                self, (Action)a, enemy
            );

            if (damage > max_damage)
                max_damage = damage;
        }


        for (j = 0; j < arena->memory_count; j++) {
            int age = arena->round - arena->memory[j].round;

            if (arena->memory[j].target == enemy &&
                arena->memory[j].actor != self &&
                arena->memory[j].damage > 0 &&
                age >= 0 && age <= 2) {
                focus += 3 - age;
            }
        }

        if (!arena->team_mode) {
            for (p = 0; p < arena->planned_target_count; p++) {
                if (arena->planned_targets[p] == enemy)
                    planned++;
            }
        }

        if (max_damage >= enemy->hp) {
            score = 100000.0
                - enemy->hp * 10.0
                - focus * 100.0;
        }
        else {
            score = enemy->damage_dealt * 0.2
                + 100.0 * (enemy->max_hp - enemy->hp)
                / enemy->max_hp;

            if (!arena->team_mode) {
                threat_damage = hell_threat_damage(enemy, self);

                if (threat_damage >= 8) {
                    score += threat_damage * 0.8;
                }
            }

            score -= focus * 45.0;
        }

        score -= planned * 200000.0;

        if (best == NULL ||
            score > best_score ||
            (score == best_score && rand() % 2 == 0)) {
            best = enemy;
            best_score = score;
        }
    }

    return best;
}


static int hell_estimate_damage(
    const Creature* self,
    Action action,
    const Creature* target)
{
    int damage;
    int defense;
    int guard;
    DamageType type;
    double crit_multiplier;

    if (self->vt->estimate_damage == NULL)
        return 0;

    damage = self->vt->estimate_damage(
        self, action, target, &type
    );

    if (damage <= 0)
        return 0;

    defense = type == DMG_MAGICAL
        ? target->magic_res
        : target->phys_def;

    if (defense < 0)
        defense = 0;

    if (defense > DEFENSE_CAP)
        defense = DEFENSE_CAP;

    guard = target->guard;

    if (guard < 0)
        guard = 0;

    if (guard > 100)
        guard = 100;

    if (guard == 100)
        return 0;

    crit_multiplier = 1.0 + self->crit_chance / 200.0;

    damage = (int)(
        damage * crit_multiplier *
        (100 - defense) / 100.0 *
        (100 - guard) / 100.0 + 0.5
        );

    if (damage < 1)
        damage = 1;

    if (damage > target->hp)
        damage = target->hp;

    return damage;
}

static int choose_hell(
    const struct Arena* arena,
    Creature* self,
    Move* move)
{
    int a;

    move->target2 = NULL;

    for (a = ACT_SKILL1; a < ACT_COUNT; a++) {
        if (self->vt->targets[a] == TARGET_ALLY &&
            self->vt->can_use(self, (Action)a, arena->round)) {

            Creature* ally = hell_wounded_ally(arena, self, 80);

            if (ally != NULL) {
                move->action = (Action)a;
                move->target = ally;
                return 1;
            }
        }
    }

    for (a = ACT_SKILL1; a < ACT_COUNT; a++) {
        if (self->vt->targets[a] == TARGET_ALLY_ANY &&
            self->vt->can_use(self, (Action)a, arena->round)) {

            Creature* ally = hell_ally_needing_shield(arena, self);

            if (ally != NULL) {
                move->action = (Action)a;
                move->target = ally;
                return 1;
            }
        }
    }

    for (a = ACT_SKILL1; a < ACT_COUNT; a++) {
        if (self->vt->targets[a] == TARGET_SELF &&
            self->vt->can_use(self, (Action)a, arena->round) &&
            self->hp * 100 <= self->max_hp * 30) {

            move->action = (Action)a;
            move->target = self;
            return 1;
        }
    }

    move->target = hell_best_enemy(arena, self, NULL);

    if (move->target == NULL)
        return 0;


    {
        Action best_action = ACT_ATTACK;
        int best_score = 0;
        Creature* best_target2 = NULL;
        int a;

        for (a = ACT_ATTACK; a < ACT_COUNT; a++) {
            TargetType type = self->vt->targets[a];
            int score = 0;
            Creature* candidate_target2 = NULL;

            if (type != TARGET_ENEMY &&
                type != TARGET_TWO_ENEMIES)
                continue;

            if (a != ACT_ATTACK &&
                !self->vt->can_use(self, (Action)a, arena->round))
                continue;

            score = hell_estimate_damage(
                self, (Action)a, move->target
            );

            if (type == TARGET_TWO_ENEMIES) {
                candidate_target2 = hell_best_enemy(
                    arena, self, move->target
                );

                if (candidate_target2 != NULL) {
                    score += hell_estimate_damage(
                        self, (Action)a, candidate_target2
                    );
                }
            }

            if (score > best_score) {
                best_score = score;
                best_action = (Action)a;
                best_target2 = candidate_target2;
            }
        }

        move->action = best_action;
        move->target2 = best_target2;
        return 1;
    }
}


const Strategy STRATEGY_HELL = {
    "адская сложность",
    choose_hell
};

const Strategy STRATEGY_RANDOM = { "играет компьютер", choose_random };