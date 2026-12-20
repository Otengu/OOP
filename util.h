#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>

char* str_dup(const char* src);

void sleep_ms(int ms);

int read_line(char* buf, size_t size);
int parse_int(const char* s, int* out);

void console_init(void);

#endif