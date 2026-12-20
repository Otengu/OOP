#ifndef ARENA_H
#define ARENA_H

#include "creature.h"

typedef struct Arena Arena;

typedef enum Difficulty {
    DIFFICULTY_NORMAL,
    DIFFICULTY_HELL
} Difficulty;

typedef struct AIActionMemory {
    const Creature* actor;
    const Creature* target;
    Action action;
    int damage;
    int round;
} AIActionMemory;

typedef void (*ArenaListener)(
    const Arena* arena,
    const Creature* attacker,
    const Move* move,
    void* ctx
    );

struct Arena {
    Creature** fighters;
    int count;
    int cap;
    int round;
    int team_mode;

    Difficulty difficulty;

    AIActionMemory* memory;
    int memory_count;
    int memory_cap;

    Creature** planned_targets;
    int planned_target_count;

    ArenaListener listener;
    void* listener_ctx;

    int (*add)(Arena* self, Creature* c);
    int (*alive_count)(const Arena* self);
    void (*set_listener)(Arena* self, ArenaListener fn, void* ctx);
    void (*play_round)(Arena* self);
    int (*teams_alive)(const Arena* self);
    int (*run)(Arena* self);
    void (*print_ranking)(const Arena* self);
    void (*destroy)(Arena* self);
};

Arena* Arena_new(void);

void Arena_record_action(
    Arena* arena,
    Creature* actor,
    const Move* move
);

#endif