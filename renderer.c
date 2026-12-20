#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "renderer.h"
#include "util.h"
#include "strategy.h"
#include "mage.h"
#include "archer.h"
#ifdef _WIN32
#include <windows.h>
#endif

#define RESET "\x1b[0m"
#define BOLD "\x1b[1m"
#define GRAY "\x1b[90m"
#define RED "\x1b[91m"
#define GREEN "\x1b[92m"
#define YELLOW "\x1b[93m"
#define HOME "\x1b[H"
#define CLEAR_ALL "\x1b[2J"
#define CLEAR_EOL "\x1b[K"
#define CLEAR_DOWN "\x1b[J"
#define HIDE_CUR "\x1b[?25l"
#define SHOW_CUR "\x1b[?25h"

#define NAME_WIDTH 11
#define TYPE_WIDTH 8

static void clear_console(void)
{
#ifdef _WIN32
	system("cls");
#else
	printf("\033[2J\033[H");
	fflush(stdout);
#endif
}

static int utf8_len(const char* s)
{
	int n = 0;
	for (; *s; s++) {
		if (((unsigned char)*s & 0xC0) != 0x80) n++;
	}
	return n;
}

static void print_padded(const char* s, int width)
{
	int i, len = utf8_len(s);
	printf("%s", s);
	for (i = len; i < width; i++) putchar(' ');
}

static void draw_bar(const Renderer* self, int hp, int max_hp)
{
	int i, filled;
	const char* color;
	const char* full = self->use_unicode ? "\xE2\x96\x88" : "#";
	const char* empty = self->use_unicode ? "\xE2\x96\x91" : "-";

	filled = hp * self->bar_width / max_hp;
	if (hp > 0 && filled == 0) filled = 1;

	if (hp * 2 > max_hp) color = GREEN;
	else if (hp * 4 > max_hp) color = YELLOW;
	else color = RED;

	printf("%s", color);
	for (i = 0; i < filled; i++) printf("%s", full);
	printf(GRAY);
	for (; i < self->bar_width; i++) printf("%s", empty);
	printf(RESET);
}

static const char* team_title(int team) { return team == 1 ? "Синие" : "Красные"; }

static void draw_team_tag(int team)
{
	const char* bg = (team == 1) ? "\x1b[44m" : "\x1b[41m";
	printf("%s\x1b[97m %s " RESET " ", bg, Creature_team_letter(team));
}

static void draw_team_status(const Arena* arena)
{
	int team, i;
	printf(" ");
	for (team = 1; team <= 2; team++) {
		int alive = 0, total = 0;
		for (i = 0; i < arena->count; i++) {
			const Creature* f = arena->fighters[i];
			if (f->team == team) {
				total++;
				if (Creature_is_alive(f)) alive++;
			}
		}
		draw_team_tag(team);
		printf("%s: %d/%d     ", team_title(team), alive, total);
	}
	printf(CLEAR_EOL "\n");
}

static void draw_fighter(const Renderer* self, const Creature* c, int team_mode)
{
	char extra[64];
	const char* mark = " ";
	const char* mark_color = RESET;

	if (c == self->hl_attacker) {
		mark = self->use_unicode ? "\xE2\x96\xB6 " : "> ";
		mark_color = GREEN;
	}
	else if (c == self->hl_target) {
		mark = self->use_unicode ? "\xE2\x97\x80 " : "< ";
		mark_color = RED;
	}

	printf(" %s%s" RESET, mark_color, mark);
	if (team_mode) draw_team_tag(c->team);

	if (!Creature_is_alive(c)) {
		printf(GRAY);
		print_padded(c->name, NAME_WIDTH);
		print_padded(c->vt->type_name, TYPE_WIDTH);
		printf("%s повержен" RESET, self->use_unicode ? "\xE2\x9C\x9D" : "x");
		printf(CLEAR_EOL "\n");
		return;
	}

	printf("%s" BOLD, c->vt->color);
	print_padded(c->name, NAME_WIDTH);
	printf(RESET "%s", c->vt->color);
	print_padded(c->vt->type_name, TYPE_WIDTH);
	printf(RESET);

	draw_bar(self, c->hp, c->max_hp);
	printf(" %3d/%-3d ", c->hp, c->max_hp);

	c->vt->describe(c, extra, sizeof(extra));
	printf(GRAY);
	if (c->strategy == &STRATEGY_HUMAN) {
		print_padded(extra, 21);
		if (c->guard > 0) printf("[защита %d%%] ", c->guard);
		if (c->strategy == &STRATEGY_HUMAN) {
			printf("%s %s", self->use_unicode ? "\xC2\xB7" : "|", c->strategy->name);
		}
		printf(RESET CLEAR_EOL "\n");
	}
	else {
		printf("%s", extra);
	}
	printf(RESET CLEAR_EOL "\n");
}

static void push_log(Renderer* self, const char* text, const char* color)
{
	LogEntry* e;
	if (self->log_count == RENDER_LOG_LINES) {
		memmove(&self->log[0], &self->log[1], sizeof(LogEntry) * (RENDER_LOG_LINES - 1));
		self->log_count--;
	}
	e = &self->log[self->log_count++];
	snprintf(e->text, RENDER_LOG_LEN, "%s", text);
	e->color = color;
}

static void draw_stat(const Renderer* self, const StatEntry* e)
{
	const Creature* a = e->attacker;
	const Move* m = &e->move;
	const char* arrow = self->use_unicode ? "\xE2\x86\x92" : "->";

	printf(" %s%s" RESET GRAY " ", a->vt->color, a->name);
	switch (a->vt->targets[m->action]) {
	case TARGET_SELF:
		printf("%s", a->vt->actions[m->action]);
		break;
	case TARGET_ALLY:
		printf("лечит %s: +%d", m->target->name, m->amount);
		break;
	default:
		printf("%s %s: ", arrow, m->target->name);
		if (m->amount > 0) printf("-%d", m->amount); else printf("заблокировано");
		if (m->target2 != NULL) {
			printf(", %s: ", m->target2->name);
			if (m->amount2 > 0) printf("-%d", m->amount2); else printf("заблокировано");
		}
		break;
	}
	printf(RESET CLEAR_EOL "\n");
}

static void draw_round_stats(const Renderer* self, const Arena* arena)
{
	int i;
	int n = self->prev_count;

	(void)arena;

	if (n > 0) {
		printf(BOLD " Попадания за раунд %d:" RESET CLEAR_EOL "\n",
			self->prev_round);

		for (i = 0; i < n; i++) {
			draw_stat(self, &self->stat_prev[i]);
		}
	}
	else {
		printf(" Попаданий за предыдущий раунд пока нет"
			CLEAR_EOL "\n");
	}
}

static void renderer_draw(Renderer* self, const Arena* arena)
{
	int i;

	clear_console();

	draw_round_stats(self, arena);

	printf(BOLD " АРЕНА СУЩЕСТВ" RESET
		"     Раунд %d     Живых: %d/%d" CLEAR_EOL "\n",
		arena->round,
		arena->alive_count(arena),
		arena->count);

	if (arena->team_mode) {
		draw_team_status(arena);
	}

	printf(" " GRAY);
	for (i = 0; i < 62; i++) {
		printf("%s", self->use_unicode ? "\xE2\x94\x80" : "-");
	}
	printf(RESET CLEAR_EOL "\n");

	for (i = 0; i < arena->count; i++) {
		draw_fighter(self, arena->fighters[i], arena->team_mode);
	}

	printf(CLEAR_EOL "\n");
	printf(" Журнал боя:" CLEAR_EOL "\n");

	for (i = 0; i < RENDER_LOG_LINES; i++) {
		if (i < self->log_count) {
			printf(" %s%s" RESET CLEAR_EOL "\n",
				self->log[i].color,
				self->log[i].text);
		}
		else {
			printf(CLEAR_EOL "\n");
		}
	}

	printf(CLEAR_DOWN);
	fflush(stdout);
}

static void log_death(Renderer* self, const Creature* c)
{
	char buf[RENDER_LOG_LEN];
	snprintf(buf, sizeof(buf), "%s повержен", c->name);
	push_log(self, buf, RED);
}

static void renderer_on_event(
	const Arena* arena,
	const Creature* attacker,
	const Move* move,
	void* ctx)
{
	Renderer* self = (Renderer*)ctx;

	if (self == NULL || arena == NULL) {
		return;
	}

	if (attacker == NULL || move == NULL) {
		self->hl_attacker = NULL;
		self->hl_target = NULL;
		self->draw(self, arena);
		return;
	}

	if (self->cur_round != arena->round) {
		self->prev_count = self->cur_count;

		if (self->prev_count > 0) {
			memcpy(
				self->stat_prev,
				self->stat_cur,
				sizeof(StatEntry) * self->prev_count
			);
		}

		self->prev_round = self->cur_round;
		self->cur_count = 0;
		self->cur_round = arena->round;
	}

	if (self->cur_count < RENDER_STAT_MAX) {
		self->stat_cur[self->cur_count].attacker = attacker;
		self->stat_cur[self->cur_count].move = *move;
		self->cur_count++;
	}

	push_log(self, attacker->last_action, attacker->vt->color);

	if (move->target != NULL &&
		!Creature_is_alive(move->target)) {
		log_death(self, move->target);
	}

	if (move->target2 != NULL &&
		move->target2 != move->target &&
		!Creature_is_alive(move->target2)) {
		log_death(self, move->target2);
	}

	self->hl_attacker = attacker;
	self->hl_target = move->target;

	self->draw(self, arena);

	sleep_ms(self->delay_ms);

	self->hl_attacker = NULL;
	self->hl_target = NULL;
}

static void renderer_attach(Renderer* self, Arena* arena)
{
	arena->set_listener(arena, renderer_on_event, self);
	printf(CLEAR_ALL HIDE_CUR);
}

static void renderer_show_statistics(const Arena* arena)
{
	int i, a;

	printf(BOLD " ИТОГОВАЯ СТАТИСТИКА БОЯ" RESET "\n");

	for (i = 0; i < arena->count; i++) {
		const Creature* f = arena->fighters[i];

		printf("\n %s%s" RESET " (%s)\n",
			f->vt->color, f->name, f->vt->type_name);

		printf("   Нанесено урона: %d\n", f->damage_dealt);
		printf("   Получено урона: %d\n", f->damage_received);

		if (strcmp(f->vt->type_name, "Маг") == 0) {
			const Mage* m = (const Mage*)f;
			printf("   Потрачено маны: %d\n", m->mana_spent);
		}
		else if (strcmp(f->vt->type_name, "Лучник") == 0) {
			const Archer* ar = (const Archer*)f;
			printf("   Потрачено стрел: %d\n", ar->arrows_spent);
		}

		printf("   Использование действий:\n");

		for (a = 0; a < ACT_COUNT; a++) {
			printf("      %s: %d\n",
				f->vt->actions[a], f->action_uses[a]);
		}
	}

	printf("\n");
}

static void renderer_show_winner(Renderer* self, const Arena* arena, int winner_team)
{
	int i, first = 1;

	self->hl_attacker = NULL;
	self->hl_target = NULL;
	self->draw(self, arena);
	printf("\n");

	renderer_show_statistics(arena);

	if (winner_team == 0) {
		printf(" Ничья: за %d раундов победителя нет\n\n", arena->round);
		return;
	}
	if (arena->team_mode) {
		printf(" " BOLD "ПОБЕДИЛА КОМАНДА: %s" RESET "\n Выжившие: ", team_title(winner_team));
		for (i = 0; i < arena->count; i++) {
			const Creature* f = arena->fighters[i];
			if (f->team == winner_team && Creature_is_alive(f)) {
				printf("%s%s (HP %d/%d)", first ? "" : ", ", f->name, f->hp, f->max_hp);
				first = 0;
			}
		}
		printf("\n\n");
	}
	else {
		for (i = 0; i < arena->count; i++) {
			const Creature* f = arena->fighters[i];
			if (Creature_is_alive(f)) {
				printf(" %s" BOLD "ПОБЕДИТЕЛЬ: %s (%s), HP %d/%d" RESET "\n\n",
					f->vt->color, f->name, f->vt->type_name, f->hp, f->max_hp);
			}
		}
	}
}

static void renderer_destroy(Renderer* self)
{
	if (self == NULL) return;
	printf(SHOW_CUR);
	fflush(stdout);
	free(self);
}

Renderer* Renderer_new(int use_unicode, int delay_ms)
{
	Renderer* r = (Renderer*)malloc(sizeof(Renderer));
	if (r == NULL) return NULL;

	r->use_unicode = use_unicode;
	r->delay_ms = delay_ms;
	r->bar_width = 20;

	r->log_count = 0;

	r->cur_count = 0;
	r->prev_count = 0;
	r->cur_round = 0;
	r->prev_round = 0;

	r->hl_attacker = NULL;
	r->hl_target = NULL;
	r->cur_count = 0;
	r->prev_count = 0;
	r->cur_round = 0;
	r->prev_round = 0;

	r->attach = renderer_attach;
	r->draw = renderer_draw;
	r->show_winner = renderer_show_winner;
	r->destroy = renderer_destroy;
	return r;
}