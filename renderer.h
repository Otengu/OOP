#ifndef RENDERER_H
#define RENDERER_H

#include "arena.h"

#define RENDER_LOG_LINES 5
#define RENDER_LOG_LEN 260

typedef struct LogEntry {
	char text[RENDER_LOG_LEN];
	const char* color;
} LogEntry;

#define RENDER_STAT_MAX 16

typedef struct StatEntry {
	const Creature* attacker;
	Move move;
} StatEntry;

typedef struct Renderer Renderer;

struct Renderer {
	int use_unicode;
	int delay_ms;
	int bar_width;

	LogEntry log[RENDER_LOG_LINES];
	int log_count;
	StatEntry stat_cur[RENDER_STAT_MAX];
	StatEntry stat_prev[RENDER_STAT_MAX];
	int cur_count;
	int prev_count;
	int cur_round;
	int prev_round;
	const Creature* hl_attacker;
	const Creature* hl_target;

	void (*attach)(Renderer* self, Arena* arena);
	void (*draw)(Renderer* self, const Arena* arena);
	void (*show_winner)(Renderer* self, const Arena* arena, int winner_team);
	void (*destroy)(Renderer* self);
};

Renderer* Renderer_new(int use_unicode, int delay_ms);

#endif