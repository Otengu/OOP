#ifndef _WIN32
#define _POSIX_C_SOURCE 199309L
#endif

#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "util.h"

#ifdef _WIN32
#include <windows.h>
#endif

char* str_dup(const char* src)
{
    size_t len = strlen(src) + 1;
    char* copy = (char*)malloc(len);
    if (copy != NULL) {
        memcpy(copy, src, len);
    }
    return copy;
}

int read_line(char* buf, size_t size)
{
    size_t len;

    fflush(stdout);
    if (fgets(buf, (int)size, stdin) == NULL) return 0;

    len = strlen(buf);
    if (len > 0 && buf[len - 1] != '\n') {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {}
    }
    while (len > 0 && isspace((unsigned char)buf[len - 1])) {
        buf[--len] = '\0';
    }
    return 1;
}

int parse_int(const char* s, int* out)
{
    char* end;
    long v;

    if (*s == '\0') return 0;
    v = strtol(s, &end, 10);
    if (*end != '\0' || v < 0 || v > 1000000L) return 0;
    *out = (int)v;
    return 1;
}

void sleep_ms(int ms)
{
    if (ms <= 0) return;
#ifdef _WIN32
    Sleep((DWORD)ms);
#else
    {
        struct timespec ts;
        ts.tv_sec = ms / 1000;
        ts.tv_nsec = (long)(ms % 1000) * 1000000L;
        nanosleep(&ts, NULL);
    }
#endif
}

void console_init(void)
{
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    SetConsoleOutputCP(65001);
    if (h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode)) {
        SetConsoleMode(h, mode | 0x0004);   
    }
#endif
}