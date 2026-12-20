#ifndef CREATURE_H
#define CREATURE_H

#include <stddef.h>

#define LAST_ACTION_LEN 240

struct Arena;
typedef struct Creature Creature;

#define CRIT_MULT 1.5
#define DEFENSE_CAP 40
#define COOLDOWN 3

typedef enum DamageType {
	DMG_PHYSICAL,
	DMG_MAGICAL
} DamageType;

typedef enum Action {
	ACT_ATTACK,
	ACT_SKILL1,
	ACT_SKILL2,
	ACT_COUNT
} Action;

typedef enum TargetType {
	TARGET_ENEMY,
	TARGET_TWO_ENEMIES,
	TARGET_ALLY,
	TARGET_SELF,
	TARGET_ALLY_ANY
} TargetType;

typedef struct Move {
	Action action;
	Creature* target;
	Creature* target2;
	int amount;
	int amount2;
} Move;

typedef struct Strategy {
	const char* name;
	int (*choose)(const struct Arena* arena, Creature* self, Move* move);
} Strategy;

typedef struct CreatureVTable {
	const char* type_name;
	const char* color;
	const char* actions[ACT_COUNT];
	TargetType targets[ACT_COUNT];
	int (*can_use)(const Creature* self, Action action, int round);
	int (*estimate_damage)(
		const Creature* self,
		Action action,
		const Creature* target,
		DamageType* type
		);

	void (*act)(Creature* self, Move* move, int round);
	int (*take_damage)(Creature* self, int dmg);
	void (*describe)(const Creature* self, char* buf, size_t size);
	void (*restore)(Creature* self);
	void (*destroy)(Creature* self);
} CreatureVTable;

struct Creature {
	const CreatureVTable* vt;
	char* name;
	int hp;
	int max_hp;
	int base_damage;
	int phys_def;
	int magic_res;
	int crit_chance;
	int damage_dealt;
	int damage_received;
	int action_uses[ACT_COUNT];
	const Strategy* strategy;
	int   team;
	int   guard;                 
	int   ready_round[ACT_COUNT]; 
	char last_action[LAST_ACTION_LEN];
};

void Creature_init(Creature* self, const CreatureVTable* vt, const char* name,
	int hp, int base_damage, int phys_def, int magic_res, int crit_chance);
int Creature_hit(Creature* self, Creature* target, double raw_dmg, DamageType type);
int Creature_strike(Creature* self, Creature* target, int damage, DamageType type, int* crit);
int Creature_roll_crit(const Creature* self);
int Creature_is_ready(const Creature* self, Action action, int round);
void Creature_start_cooldown(Creature* self, Action action, int round);
void Creature_release(Creature* self);
int Creature_is_alive(const Creature* self);
int Creature_default_take_damage(Creature* self, int dmg);
int  Creature_is_enemy(const Creature* a, const Creature* b);
const char* Creature_team_letter(int team);

#endif