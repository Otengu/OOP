#if defined(_MSC_VER) && defined(_DEBUG)
#define _CRT_MAP_ALLOC
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif 

#include "util.h"
#include "arena.h"
#include "renderer.h"
#include "human.h"
#include "setup.h"

int main(int argc, char* argv[])
{
	Arena* arena;
	Renderer* renderer;
	int winner_team;
	Creature* hero;
	unsigned seed = (unsigned)time(NULL);
	int use_unicode = 1;
	int delay_ms = 600;
	int i;

	console_init();

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--ascii") == 0) use_unicode = 0;
		else if (strcmp(argv[i], "--fast") == 0) delay_ms = 100;
		else seed = (unsigned)atoi(argv[i]);
	}
	srand(seed);

	arena = Setup_create_arena();
	if (arena == NULL) {
		printf("Не удалось подготовить арену\n");
		return 1;
	}

	hero = Human_choose_hero(arena);

	renderer = Renderer_new(use_unicode, delay_ms);
	renderer->attach(renderer, arena);
	renderer->draw(renderer, arena);
	sleep_ms(delay_ms * 2);

	winner_team = arena->run(arena);

	renderer->show_winner(renderer, arena, winner_team);
	if (hero != NULL) {
		int won = (winner_team != 0 && hero->team == winner_team);
		if (arena->team_mode) printf(" %s\n", won ? "Ваша команда победила!" : "Ваша команда проиграла.");
		else                  printf(" %s\n", won ? "Ваш боец победил!" : "Ваш боец проиграл.");
	}
	arena->print_ranking(arena);
	printf(" (зерно генератора: %u)\n", seed);

	renderer->destroy(renderer);
	arena->destroy(arena);

#if defined(_MSC_VER) && defined(_DEBUG)
	_CrtDumpMemoryLeaks();
#endif
	return 0;
}