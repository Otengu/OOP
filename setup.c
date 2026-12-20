#include <stdio.h>
#include <stdlib.h>
#include "setup.h"
#include "util.h"
#include "warrior.h"
#include "mage.h"
#include "archer.h"
#include "strategy.h"

typedef struct HeroDef {
    const char* name;
    Creature* (*create)(const char* name);
} HeroDef;

static const HeroDef POOL[] = {
    { "Конан",      Warrior_new },
    { "Брунгильда", Warrior_new },
    { "Мерлин",     Mage_new },
    { "Гэндальф",   Mage_new },
    { "Леголас",    Archer_new },
    { "Робин",      Archer_new }
};
#define POOL_SIZE ((int)(sizeof(POOL) / sizeof(POOL[0])))

static int ask_mode(void)
{
    char line[32];
    int v;

    printf("\n Режим боя:\n"
        "   1. Каждый сам за себя\n"
        "   2. Командный бой (команда А против команды Б)\n");
    for (;;) {
        printf(" Режим > ");
        if (!read_line(line, sizeof(line))) return 1;
        if (parse_int(line, &v) && (v == 1 || v == 2)) return v;
        printf(" Неверный ввод: введите 1 или 2\n");
    }
}

static Difficulty ask_difficulty(void)
{
    char line[32];
    int v;

    printf("\n Сложность боя:\n"
        "   1. Обычная\n"
        "   2. Адская\n");

    for (;;) {
        printf(" Сложность > ");

        if (!read_line(line, sizeof(line)))
            return DIFFICULTY_NORMAL;

        if (parse_int(line, &v) && (v == 1 || v == 2)) {
            return v == 1
                ? DIFFICULTY_NORMAL
                : DIFFICULTY_HELL;
        }

        printf(" Введите 1 или 2\n");
    }
}

static int ask_distribution(int team_mode)
{
    char line[32];
    int v, max = team_mode ? 3 : 2;

    if (team_mode) {
        printf("\n Как составить бой?\n"
            "   1. Вручную\n"
            "   2. Автоматически (случайно, поровну)\n"
            "   3. Автоматически (в каждой команде по одному воину, магу и лучнику)\n");
    }
    else {
        printf("\n Кого добавить на арену?\n"
            "   1. Выбрать участников вручную\n"
            "   2. Добавить всех бойцов\n");
    }
    for (;;) {
        printf(" Выбор > ");
        if (!read_line(line, sizeof(line))) return 2;
        if (parse_int(line, &v) && v >= 1 && v <= max) return v;
        printf(" Неверный ввод: введите число от 1 до %d\n", max);
    }
}

static void auto_assign(int* assign, int team_mode)
{
    int order[POOL_SIZE], i, j, tmp;

    for (i = 0; i < POOL_SIZE; i++) order[i] = i;
    for (i = POOL_SIZE - 1; i > 0; i--) {
        j = rand() % (i + 1);
        tmp = order[i];
        order[i] = order[j];
        order[j] = tmp;
    }
    for (i = 0; i < POOL_SIZE; i++) {
        assign[order[i]] = team_mode ? (i % 2) + 1 : 1;
    }
}

static void auto_assign_balanced(Creature* const* pool, int* assign, int team_mode)
{
    int used[POOL_SIZE];
    int i, j, flip, leftover = 0;

    for (i = 0; i < POOL_SIZE; i++) {
        used[i] = 0;
        assign[i] = 1;
    }
    if (!team_mode) return;

    for (i = 0; i < POOL_SIZE; i++) {
        if (used[i]) continue;
        used[i] = 1;

        for (j = i + 1; j < POOL_SIZE; j++) {
            if (!used[j] && pool[j]->vt == pool[i]->vt) break;
        }
        if (j < POOL_SIZE) {
            used[j] = 1;
            flip = rand() % 2;
            assign[i] = flip + 1;
            assign[j] = 2 - flip;
        }
        else {
            assign[i] = (leftover++ % 2) + 1;
        }
    }
}

static void fill_defaults(int* assign, int from, int team_mode)
{
    int j;
    for (j = from; j < POOL_SIZE; j++) {
        assign[j] = team_mode ? (j % 2) + 1 : 1;
    }
}

static int ask_assignments(Creature* const* pool, int team_mode, int* assign)
{
    char line[32];
    int i, v, max = team_mode ? 2 : 1;

    if (team_mode) {
        printf("\n Составьте бой:\n");
        printf(" (1 - команда А (синяя), 2 - команда Б (красная), 0 - не участвует)\n");
    }
    else {
        printf("\n Добавьте бойцов на арену:\n");
        printf(" (1 - добавить на арену, 0 - не добавлять)\n");
    }

    for (i = 0; i < POOL_SIZE; i++) {
        for (;;) {
            printf("   %d. %s (%s, HP %d) > ", i + 1, pool[i]->name,
                pool[i]->vt->type_name, pool[i]->hp);
            if (!read_line(line, sizeof(line))) {
                fill_defaults(assign, i, team_mode);
                return 0;
            }
            if (parse_int(line, &v) && v <= max) {
                assign[i] = v;
                break;
            }
            printf("   Неверный ввод: введите число от 0 до %d\n", max);
        }
    }
    return 1;
}

static int validate(const int* assign, int team_mode, const char** error)
{
    int i, count[3] = { 0, 0, 0 };

    for (i = 0; i < POOL_SIZE; i++) {
        if (assign[i] > 0) count[assign[i]]++;
    }
    if (team_mode) {
        if (count[1] == 0 || count[2] == 0) {
            *error = "В каждой команде должен быть хотя бы один боец";
            return 0;
        }
    }
    else if (count[1] < 2) {
        *error = "Нужно минимум 2 бойца";
        return 0;
    }
    return 1;
}

Arena* Setup_create_arena(void)
{
    Creature* pool[POOL_SIZE];
    int assign[POOL_SIZE];
    const char* error = "";
    int i, team_mode, distribution, next_team = 0;
    Arena* arena;

    for (i = 0; i < POOL_SIZE; i++) {
        pool[i] = POOL[i].create(POOL[i].name);
        if (pool[i] == NULL) {
            while (--i >= 0) pool[i]->vt->destroy(pool[i]);
            return NULL;
        }
    }

    arena = Arena_new();
    if (arena == NULL) {
        for (i = 0; i < POOL_SIZE; i++) pool[i]->vt->destroy(pool[i]);
        return NULL;
    }

    team_mode = (ask_mode() == 2);
    arena->team_mode = team_mode;

    arena->difficulty = ask_difficulty();

    distribution = ask_distribution(team_mode);

    for (;;) {
        if (distribution == 2)      auto_assign(assign, team_mode);
        else if (distribution == 3) auto_assign_balanced(pool, assign, team_mode);
        else                        ask_assignments(pool, team_mode, assign);
        if (validate(assign, team_mode, &error)) break;
        printf("\n %s. Попробуйте ещё раз.\n", error);
    }

    for (i = 0; i < POOL_SIZE; i++) {
        if (assign[i] > 0) {
            pool[i]->team = team_mode ? assign[i] : ++next_team;

            if (arena->difficulty == DIFFICULTY_HELL)
                pool[i]->strategy = &STRATEGY_HELL;
            else
                pool[i]->strategy = &STRATEGY_RANDOM;

            if (!arena->add(arena, pool[i]))
                pool[i]->vt->destroy(pool[i]);
        }
        else {
            pool[i]->vt->destroy(pool[i]);
        }
    }
    return arena;
}