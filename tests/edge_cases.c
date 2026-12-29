
#include <stdio.h>
#include <limits.h>
#include "../main.h"
 
/*
 * Build twice to compare our _printf with glibc's printf
 * (see the Testing section of README.md for the exact commands).
 * Each line shows what was printed between [ ], then the return value.
 */
#ifdef USE_GLIBC
#define P printf
#else
#define P _printf
#endif
 
#define RUN(label, call) do { \
	int r; \
	fprintf(stderr, "%-22s [", label); \
	r = call; \
	fflush(stdout); \
	fprintf(stderr, "] ret=%d\n", r); \
} while (0)
 
/**
 * main - runs the edge cases
 *
 * Return: 0
 */
int main(void)
{
	RUN("two ints", P("%d %d", 1, 2));
	RUN("INT_MIN", P("%d", INT_MIN));
	RUN("NULL string", P("%s", (char *)NULL));
	RUN("percent", P("100%%"));
	RUN("trailing %", P("abc%"));
	RUN("unknown %q", P("%q|"));
	RUN("unknown %y", P("%y|"));
	return (0);
}
 
