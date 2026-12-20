#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arena.h"
#include "mage.h"
#include "archer.h"

#define MAX_ROUNDS 200
#define RESTORE_EVERY 5
#define RESTORE_HP 5

#define ACTIONS_PER_FIGHTER 8

void Arena_record_action(Arena* arena, Creature* actor, const Move* move)
{
	int i;
	int actor_count = 0;
	int oldest = -1;

	if (arena == NULL || actor == NULL || move == NULL)
		return;

	for (i = 0; i < arena->memory_count; i++) {
		if (arena->memory[i].actor == actor) {
			if (oldest == -1)
				oldest = i;
			actor_count++;
		}
	}

	if (actor_count >= ACTIONS_PER_FIGHTER && oldest != -1) {
		memmove(
			&arena->memory[oldest],
			&arena->memory[oldest + 1],
			sizeof(AIActionMemory) * (arena->memory_count - oldest - 1)
		);
		arena->memory_count--;
	}

	if (arena->memory_count == arena->memory_cap) {
		int new_cap = arena->memory_cap == 0 ? 16 : arena->memory_cap * 2;
		AIActionMemory* tmp = (AIActionMemory*)realloc(
			arena->memory,
			sizeof(AIActionMemory) * new_cap
		);

		if (tmp == NULL)
			return;

		arena->memory = tmp;
		arena->memory_cap = new_cap;
	}

	arena->memory[arena->memory_count].actor = actor;
	arena->memory[arena->memory_count].target = move->target;
	arena->memory[arena->memory_count].action = move->action;
	arena->memory[arena->memory_count].damage =
		(move->target != NULL &&
			Creature_is_enemy(actor, move->target))
		? move->amount : 0;
	arena->memory[arena->memory_count].round = arena->round;
	arena->memory_count++;

	
	if (move->target2 != NULL) {
		Move second_move = *move;
		second_move.target = move->target2;
		second_move.target2 = NULL;
		second_move.amount = move->amount2;

		Arena_record_action(arena, actor, &second_move);
	}
}

static int arena_add(Arena* self, Creature* c)
{
	if (c == NULL) return 0;
	if (self->count == self->cap) {
		int new_cap = self->cap * 2;
		Creature** tmp = (Creature**)realloc(self->fighters, sizeof(Creature*) * new_cap);
		if (tmp == NULL) return 0;
		self->fighters = tmp;
		self->cap = new_cap;
	}
	self->fighters[self->count++] = c;
	return 1;
}

static int arena_alive_count(const Arena* self)
{
	int i, n = 0;
	for (i = 0; i < self->count; i++) {
		if (Creature_is_alive(self->fighters[i])) n++;
	}
	return n;
}

static void arena_set_listener(Arena* self, ArenaListener fn, void* ctx)
{
	self->listener = fn;
	self->listener_ctx = ctx;
}

static int arena_teams_alive(const Arena* self)
{
	int i, j, n = 0;
	for (i = 0; i < self->count; i++) {
		int seen = 0;
		if (!Creature_is_alive(self->fighters[i])) continue;
		for (j = 0; j < i; j++) {
			if (Creature_is_alive(self->fighters[j]) &&
				self->fighters[j]->team == self->fighters[i]->team) {
				seen = 1;
				break;
			}
		}
		if (!seen) n++;
	}
	return n;
}

static int arena_is_defense_move(const Creature* fighter, const Move* move)
{
	TargetType type = fighter->vt->targets[move->action];

	if (move->action == ACT_SKILL1 && type == TARGET_SELF)
		return 1;

	if (move->action == ACT_SKILL2 &&
		move->target != NULL &&
		!Creature_is_enemy(fighter, move->target))
		return 1;

	return 0;
}

static void arena_play_round(Arena* self)
{
	int i, j, temp;
	Move* moves;
	int* planned;
	int* order;
	Creature** planned_targets;

	moves = (Move*)malloc(sizeof(Move) * self->count);
	planned = (int*)calloc(self->count, sizeof(int));
	order = (int*)malloc(sizeof(int) * self->count);
	planned_targets = (Creature**)malloc(
		sizeof(Creature*) * (self->count * 2 + 1)
	);

	if (moves == NULL || planned == NULL ||
		order == NULL || planned_targets == NULL) {
		free(moves);
		free(planned);
		free(order);
		free(planned_targets);
		return;
	}

	if (self->listener != NULL) {
		self->listener(self, NULL, NULL, self->listener_ctx);
	}

	for (i = 0; i < self->count; i++) {
		order[i] = i;

		if (Creature_is_alive(self->fighters[i])) {
			self->fighters[i]->guard = 0;
		}
	}

	self->planned_targets = planned_targets;
	self->planned_target_count = 0;
	for (i = 0; i < self->count; i++) {
		Creature* fighter = self->fighters[i];

		if (!Creature_is_alive(fighter)) continue;

		if (!fighter->strategy->choose(self, fighter, &moves[i]))
			continue;

		moves[i].amount = 0;
		moves[i].amount2 = 0;
		planned[i] = 1;

		if (moves[i].target != NULL &&
			Creature_is_enemy(fighter, moves[i].target)) {
			self->planned_targets[self->planned_target_count++] =
				moves[i].target;
		}

		if (moves[i].target2 != NULL &&
			Creature_is_enemy(fighter, moves[i].target2)) {
			self->planned_targets[self->planned_target_count++] =
				moves[i].target2;
		}
	}

	self->planned_targets = NULL;
	self->planned_target_count = 0;

	for (i = self->count - 1; i > 0; i--) {
		j = rand() % (i + 1);
		temp = order[i];
		order[i] = order[j];
		order[j] = temp;
	}

	for (i = 0; i < self->count; i++) {
		int idx = order[i];
		Creature* fighter = self->fighters[idx];
		Move* move = &moves[idx];

		if (!planned[idx]) continue;
		if (!Creature_is_alive(fighter)) continue;
		if (!arena_is_defense_move(fighter, move)) continue;

		if (move->target == NULL ||
			!Creature_is_alive(move->target))
			continue;

		fighter->vt->act(fighter, move, self->round);
		Arena_record_action(self, fighter, move);
		planned[idx] = 0;

		if (self->listener != NULL) {
			self->listener(self, fighter, move, self->listener_ctx);
		}
	}

	for (i = 0; i < self->count; i++) {
		int idx = order[i];
		Creature* fighter = self->fighters[idx];
		Move* move = &moves[idx];

		if (!planned[idx]) continue;
		if (!Creature_is_alive(fighter)) continue;

		if (move->target == NULL ||
			!Creature_is_alive(move->target))
			continue;

		fighter->vt->act(fighter, move, self->round);
		Arena_record_action(self, fighter, move);

		if (self->listener != NULL) {
			self->listener(self, fighter, move, self->listener_ctx);
		}

		if (self->teams_alive(self) < 2) break;
	}

	free(moves);
	free(planned);
	free(order);
	free(planned_targets);
}


static void arena_restore_survivors(Arena* self)
{
	int i;
	for (i = 0; i < self->count; i++) {
		Creature* c = self->fighters[i];
		if (!Creature_is_alive(c)) continue;

		c->hp += RESTORE_HP;
		if (c->hp > c->max_hp) c->hp = c->max_hp;
		c->vt->restore(c);
	}
}

static int arena_run(Arena* self)
{
	int i;
	int result = 0;

	while (self->teams_alive(self) > 1 &&
		self->round < MAX_ROUNDS) {

		self->round++;
		self->play_round(self);

		if (self->round % RESTORE_EVERY == 0 &&
			self->teams_alive(self) > 1) {
			arena_restore_survivors(self);
		}
	}

	if (self->teams_alive(self) == 1) {
		for (i = 0; i < self->count; i++) {
			if (Creature_is_alive(self->fighters[i])) {
				result = self->fighters[i]->team;
				break;
			}
		}
	}


	return result;
}

static int cmp_damage_desc(const void* a, const void* b)
{
	const Creature* x = *(const Creature* const*)a;
	const Creature* y = *(const Creature* const*)b;
	if (x->damage_dealt != y->damage_dealt) {
		return y->damage_dealt - x->damage_dealt;
	}
	return strcmp(x->name, y->name);
}

static void arena_print_ranking(const Arena* self)
{
	int i;
	Creature** copy = (Creature**)malloc(sizeof(Creature*) * self->count);
	if (copy == NULL) return;

	memcpy(copy, self->fighters, sizeof(Creature*) * self->count);
	qsort(copy, self->count, sizeof(Creature*), cmp_damage_desc);

	printf(" Рейтинг по нанесенному урону:\n");
	for (i = 0; i < self->count; i++) {
		printf("   %d. %s%s%s (%s%s%s) - %d\n", i + 1,
			copy[i]->vt->color, copy[i]->name, "\x1b[0m",
			copy[i]->vt->type_name,
			self->team_mode ? ", команда " : "",
			self->team_mode ? Creature_team_letter(copy[i]->team) : "",
			copy[i]->damage_dealt);
	}
	free(copy);
}

static void arena_destroy(Arena* self)
{
	int i;
	if (self == NULL) return;
	for (i = 0; i < self->count; i++) {
		self->fighters[i]->vt->destroy(self->fighters[i]);
	}
	free(self->fighters);
	free(self->memory);
	free(self);
}

Arena* Arena_new(void)
{
	Arena* a = (Arena*)malloc(sizeof(Arena));
	if (a == NULL) return NULL;

	a->cap = 4;
	a->count = 0;
	a->round = 0;
	a->fighters = (Creature**)malloc(sizeof(Creature*) * a->cap);
	if (a->fighters == NULL) {
		free(a);
		return NULL;
	}
	a->listener = NULL;
	a->listener_ctx = NULL;
	a->team_mode = 0;
	a->difficulty = DIFFICULTY_NORMAL;
	a->memory = NULL;
	a->memory_count = 0;
	a->memory_cap = 0;
	a->planned_targets = NULL;
	a->planned_target_count = 0;

	a->add = arena_add;
	a->alive_count = arena_alive_count;
	a->set_listener = arena_set_listener;
	a->play_round = arena_play_round;
	a->run = arena_run;
	a->print_ranking = arena_print_ranking;
	a->destroy = arena_destroy;
	a->teams_alive = arena_teams_alive;
	return a;
}