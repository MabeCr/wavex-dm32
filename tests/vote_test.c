// host test: vote.c against a simulated system of sites that all carry the same calls.
//   gcc -Wall -o /tmp/vote_test tests/vote_test.c src/vote.c && /tmp/vote_test
#include <stdio.h>
#include <stdlib.h>
#include "../src/vote.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

// the world: each site's signal as heard by us, whether a call is on the air, what the radio has tuned
#define NS 4
static int sig[NS];			// dBm per site; -130: nothing
static int on_air;			// a call is on every site
static int tuned, full, samples, fulls;
static vote_t v;

static void do_act(vote_act_t a)
{
	for (int guard = 0; a.act != VA_NONE && guard < 20; guard++) {
		if (a.act == VA_PROBE) { tuned = a.m; full = 0; return; }
		if (a.act == VA_FULL) { tuned = a.m; full = 1; fulls++; return; }
		if (a.act == VA_SAMPLE) { samples++; a = vote_sample(&v, sig[a.m]); continue; }	// (the radio goes back to the voted site after)
	}
}
static void run(uint32_t ms)
{
	for (uint32_t t = 0; t < ms; t += 20) {
		int carrier = on_air && sig[tuned] > -110;
		do_act(vote_tick(&v, 20, carrier, carrier && full, sig[tuned]));
	}
}
static void reset(int thr, int margin, int peek, int start)
{
	for (int i = 0; i < NS; i++) sig[i] = -130;
	on_air = 0; tuned = start; full = 1; samples = fulls = 0;
	vote_cfg(&v, NS, thr, margin, peek);
	do_act(vote_start(&v, start));
}

int main(void)
{
	// 1. a quiet system: nobody is voted until a call is heard, so the radio keeps sweeping the sites like a scan,
	//    the voted site stays the one it started on
	reset(0, 0, 1, 2); run(2000);
	CHECK(vote_cur(&v) == 2, "quiet: the voted site is still the start site (%d)", vote_cur(&v));
	{ int seen[NS] = { 0 }; for (int i = 0; i < 200; i++) { run(20); seen[tuned] = 1; } int all = 1; for (int i = 0; i < NS; i++) all &= seen[i];
	  CHECK(all, "quiet: every site is looked at"); }

	// 2. a call with the voted site weak: the sweep finds it, the round votes the strongest
	reset(0, 0, 1, 0); sig[0] = -120; sig[1] = -80; sig[2] = -60; sig[3] = -95;
	run(1000); on_air = 1; run(3000);
	CHECK(vote_cur(&v) == 2 && tuned == 2 && full, "round: the strongest site (-60) is voted, got %d", vote_cur(&v));

	// 3. margin: when a call is first heard on site 0, a site 3 dB better does not take it, one 10 dB better does
	reset(0, 6, 1, 0); on_air = 1; sig[0] = -70; sig[1] = -67; sig[2] = -120; sig[3] = -120;
	run(3000);
	CHECK(vote_cur(&v) == 0, "margin: site 0 holds against one 3 dB better, got %d", vote_cur(&v));
	reset(0, 6, 1, 0); on_air = 1; sig[0] = -70; sig[1] = -60; sig[2] = -120; sig[3] = -120;
	run(3000);
	CHECK(vote_cur(&v) == 1, "margin: a site 10 dB better wins, got %d", vote_cur(&v));

	// 4. a site above the threshold is never left in a call: no peeks
	reset(0, 6, 1, 0); on_air = 1; sig[0] = -60; sig[1] = -120; sig[2] = -120; sig[3] = -120;
	run(1000); int before = samples; run(10000);
	CHECK(vote_cur(&v) == 0 && samples == before, "a strong site is not peeked away from (%d samples)", samples - before);

	// 5. a call that fades on the voted site moves to another one while it lasts (peek)
	reset(0, 6, 1, 0); sig[0] = -70; sig[1] = -120; sig[2] = -120; sig[3] = -120;
	on_air = 1; run(1500);
	CHECK(vote_cur(&v) == 0, "call starts on site 0");
	sig[0] = -105; sig[2] = -75;			// site 0 fades under the threshold, site 2 is good
	run(8000);
	CHECK(vote_cur(&v) == 2 && tuned == 2, "the call moved to the good site, got %d", vote_cur(&v));

	// 6. with peeks off a weak site keeps the call
	reset(0, 6, 0, 0); sig[0] = -70; sig[1] = -120; sig[2] = -120; sig[3] = -120;
	run(1000); on_air = 1; run(1500); sig[0] = -105; sig[2] = -75; before = samples; run(8000);
	CHECK(vote_cur(&v) == 0 && samples == before, "peek off: no sampling, stays");

	// 7. between calls a strong site is held, and the next call is heard there at once
	reset(0, 6, 1, 0); sig[0] = -60; sig[1] = -120; sig[2] = -120; sig[3] = -120;
	run(1000); on_air = 1; run(3000); on_air = 0; run(3000);	// call ends: strong site 0
	int f = fulls; tuned = 0; full = 1; run(10000);
	CHECK(vote_cur(&v) == 0 && fulls == f && tuned == 0, "held on the strong site while idle");
	on_air = 1; run(100);
	CHECK(v.ph == 4, "a call on the held site is a call at once (phase %d)", v.ph);

	// 8. after RECHECK of silence a sweep looks again (a call that the held site does not carry)
	reset(0, 6, 1, 0); sig[0] = -60; sig[1] = -120; sig[2] = -120; sig[3] = -120;
	run(1000); on_air = 1; run(3000); on_air = 0; run(2000);
	f = fulls; int saw_probe = 0;
	for (int i = 0; i < 40000 / 20; i++) { vote_act_t a = vote_tick(&v, 20, 0, 0, sig[tuned]); if (a.act == VA_PROBE) saw_probe = 1; if (a.act == VA_PROBE) tuned = a.m; if (a.act == VA_FULL) { tuned = a.m; full = 1; } }
	CHECK(saw_probe, "a sweep after RECHECK");
	CHECK(tuned == 0, "and back on the voted site (tuned %d)", tuned);

	// 9. defaults and limits
	vote_cfg(&v, 40, 0, 0, 1); CHECK(v.n == VOTE_MAX && v.thr == -90 && v.margin == 6, "defaults");
	vote_cfg(&v, 3, -100, 9, 0); CHECK(v.thr == -100 && v.margin == 9 && !v.peek, "settings kept");

	printf(fails ? "%d FAILED\n" : "vote_test: all passed\n", fails);
	return fails != 0;
}
