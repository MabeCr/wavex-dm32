// Host test of the heard-lately list: gcc -o build/heard_test tests/heard_test.c src/heard.c
#include <stdio.h>
#include "../src/heard.h"
static int bad;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad++; } } while (0)
int main(void)
{
	heard_t h[4];
	heard_clear();
	CHECK(heard_get(5, h, 3) == 0);
	heard_note(5, 100, 91, 1, 0, 0); heard_note(5, 200, 91, 1, 0, 0); heard_note(5, 300, 92, 1, 0, 0);
	CHECK(heard_get(5, h, 3) == 3 && h[0].src == 300 && h[1].src == 200 && h[2].src == 100);	// newest first
	heard_note(5, 100, 91, 1, 0, 0);									// again: once, on top
	CHECK(heard_get(5, h, 4) == 3 && h[0].src == 100 && h[1].src == 300 && h[2].src == 200);
	heard_note(5, 100, 92, 1, 0, 0);									// the same caller on another TG: its own line
	CHECK(heard_get(5, h, 4) == 4 && h[0].dst == 92 && h[1].dst == 91);
	CHECK(heard_get(5, h, 2) == 2);										// at most max
	CHECK(heard_get(6, h, 3) == 0);										// another scope sees none
	heard_note(6, 100, 91, 1, 0, 0);
	CHECK(heard_get(6, h, 3) == 1 && heard_get(5, h, 4) == 4);
	uint32_t s = heard_seq();
	heard_note(6, 100, 91, 1, 0, 0);									// a repeat of the top call: no change
	CHECK(heard_seq() == s);
	heard_note(6, 100, 91, 1, 2, 0);									// the site changed: a change
	CHECK(heard_seq() != s && heard_get(6, h, 1) == 1 && h[0].site == 2);
	heard_note(7, 0, 91, 1, 0, 0); heard_note(7, 555, 91, 1, 0, 555);					// no caller, our own ID
	CHECK(heard_get(7, h, 3) == 0);
	heard_clear();
	for (uint32_t i = 1; i <= 20; i++) heard_note(1, i, 9, 1, 0, 0);					// full: the oldest goes
	CHECK(heard_get(1, h, 4) == 4 && h[0].src == 20 && h[3].src == 17);
	heard_t big[HEARD_MAX + 3];
	CHECK(heard_get(1, big, HEARD_MAX + 3) == HEARD_MAX);
	printf(bad ? "heard_test: %d FAILED\n" : "heard_test: ok\n", bad);
	return bad != 0;
}
