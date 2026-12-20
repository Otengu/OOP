#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "human.h"
#include "strategy.h"
#include "util.h"
#include "mage.h"
#include "archer.h"

static int has_target(const struct Arena* arena, const Creature* self, TargetType type)
{
    int i;
    for (i = 0; i < arena->count; i++) {
        if (Strategy_is_target(self, arena->fighters[i], type)) return 1;
    }
    return 0;
}

static Creature* ask_target(const struct Arena* arena, const Creature* self, TargetType type, const char* title)
{
    char line[32];
    int i, n = 0, number, k;

    printf(" %s\n", title);
    for (i = 0; i < arena->count; i++) {
        const Creature* f = arena->fighters[i];
        if (Strategy_is_target(self, f, type)) {
            n++;
            printf("   %d. %s (%s), HP %d/%d\n", n, f->name, f->vt->type_name, f->hp, f->max_hp);
        }
    }

    for (;;) {
        printf(" Цель > ");
        if (!read_line(line, sizeof(line)) ||
            ((line[0] == 'a' || line[0] == 'A') && line[1] == '\0')) return NULL;

        if (parse_int(line, &number) && number >= 1 && number <= n) {
            k = number;
            for (i = 0; i < arena->count; i++) {
                Creature* f = arena->fighters[i];
                if (Strategy_is_target(self, f, type) && --k == 0) return f;
            }
        }
        printf(" Неверный ввод: введите число от 1 до %d или a\n", n);
    }
}

static int auto_battle(const struct Arena* arena, Creature* self, Move* move)
{
    if (arena->difficulty == DIFFICULTY_HELL) {
        self->strategy = &STRATEGY_HELL;
        return STRATEGY_HELL.choose(arena, self, move);
    }

    self->strategy = &STRATEGY_RANDOM;
    return STRATEGY_RANDOM.choose(arena, self, move);
}

static int human_choose(const struct Arena* arena, Creature* self, Move* move)
{
    char line[32];
    int a, number;

    if (!has_target(arena, self, TARGET_ENEMY)) return 0;

    printf("\n Ваш ход: %s%s\x1b[0m (%s), HP %d/%d",
        self->vt->color, self->name, self->vt->type_name,
        self->hp, self->max_hp);

    if (strcmp(self->vt->type_name, "Маг") == 0) {
        Mage* mage = (Mage*)self;
        printf(" | Мана %d/%d", mage->mana, mage->max_mana);
    }
    else if (strcmp(self->vt->type_name, "Лучник") == 0) {
        Archer* archer = (Archer*)self;
        printf(" | Стрелы %d/%d", archer->arrows, archer->max_arrows);
    }

    printf("\n Выберите действие:\n");

    for (a = 0; a < ACT_COUNT; a++) {
        printf(" %d. %s", a + 1, self->vt->actions[a]);

        if (strcmp(self->vt->type_name, "Маг") == 0) {
            if (a == ACT_ATTACK)  printf(" (3 маны)");
            if (a == ACT_SKILL1)  printf(" (6 маны)");
            if (a == ACT_SKILL2)  printf(" (3 маны)");
        }
        else if (strcmp(self->vt->type_name, "Лучник") == 0) {
            if (a == ACT_ATTACK) {
                if (((Archer*)self)->arrows > 0)
                    printf(" (1 стрела)");
                else
                    printf(" (кинжал, бесплатно)");
            }
            if (a == ACT_SKILL1) printf(" (2 стрелы)");
            if (a == ACT_SKILL2) printf(" (2 стрелы)");
        }
  
        if (!Creature_is_ready(self, (Action)a, arena->round)) {
            printf(" (перезарядка: %d)", self->ready_round[a] - arena->round);
        }
        else if (!self->vt->can_use(self, (Action)a, arena->round)) {
            printf(" (не хватает ресурса)");
        }
        else if (!has_target(arena, self, self->vt->targets[a])) {
            printf(" (некого лечить)");
        }
        printf("\n");
    }
    printf("   a. автобой (дальше за вас играет компьютер)\n");

    for (;;) {
        printf(" Действие > ");
        if (!read_line(line, sizeof(line)) ||
            ((line[0] == 'a' || line[0] == 'A') && line[1] == '\0')) return auto_battle(arena, self, move);

        if (parse_int(line, &number) && number >= 1 && number <= ACT_COUNT &&
            self->vt->can_use(self, (Action)(number - 1), arena->round) &&
            has_target(arena, self, self->vt->targets[number - 1])) break;
        printf(" Это действие сейчас недоступно, выберите другое\n");
    }

    move->action = (Action)(number - 1);
    move->target2 = NULL;

    switch (self->vt->targets[move->action]) {
    case TARGET_ALLY_ANY:
        move->target = ask_target(
            arena, self, TARGET_ALLY_ANY, "Кого защитить щитом:"
        );
        break;
    case TARGET_SELF:
        move->target = self;
        return 1;
    case TARGET_ALLY:
        move->target = ask_target(arena, self, TARGET_ALLY, "Кого вылечить:");
        break;
    case TARGET_TWO_ENEMIES:
        move->target = ask_target(arena, self, TARGET_ENEMY, "Цель первой стрелы:");
        if (move->target != NULL) {
            move->target2 = ask_target(arena, self, TARGET_ENEMY, "Цель второй стрелы:");
            if (move->target2 == NULL) return auto_battle(arena, self, move);
        }
        break;
    default:
        move->target = ask_target(arena, self, TARGET_ENEMY, "Выберите цель:");
        break;
    }
    if (move->target == NULL) return auto_battle(arena, self, move);
    return 1;
}

const Strategy STRATEGY_HUMAN = { "управляете вы", human_choose };

Creature* Human_choose_hero(Arena* arena)
{
    char line[32];
    int i, number;

    printf("\n Выберите своего бойца (Enter - только наблюдать):\n");
    for (i = 0; i < arena->count; i++) {
        const Creature* c = arena->fighters[i];
        printf("   %d. %s (%s)", i + 1, c->name, c->vt->type_name);
        if (arena->team_mode) printf(", команда %s", Creature_team_letter(c->team));
        printf("\n");
    }
    printf(" Во время боя вводите номер цели или a (автобой).\n");

    for (;;) {
        printf(" Номер > ");
        if (!read_line(line, sizeof(line)) || line[0] == '\0') return NULL;

        if (parse_int(line, &number) && number >= 1 && number <= arena->count) {
            Creature* hero = arena->fighters[number - 1];
            hero->strategy = &STRATEGY_HUMAN;
            return hero;
        }
        printf(" Неверный ввод: введите число от 1 до %d или нажмите Enter\n", arena->count);
    }
}