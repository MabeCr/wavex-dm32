// SPDX-License-Identifier: GPL-3.0-or-later
#include "mini.h"
#include "satset.h"

static int check_digit_ok(const char *l)
{
	int sum = 0;
	for (int i = 0; i < 68; i++) { char c = l[i]; if (c >= '0' && c <= '9') sum += c - '0'; else if (c == '-') sum++; }
	return l[68] >= '0' && l[68] <= '9' && sum % 10 == l[68] - '0';
}
uint32_t satset_norad(const char *l)
{
	if (!l || (l[0] != '1' && l[0] != '2') || l[1] != ' ') return 0;
	uint32_t v = 0; int i = 2;
	if (l[i] >= 'A' && l[i] <= 'Z') {			// Alpha-5: A-Z without I and O stand for 10-33
		static const char a5[] = "ABCDEFGHJKLMNPQRSTUVWXYZ";
		int k = 0; while (a5[k] && a5[k] != l[i]) k++;
		if (!a5[k]) return 0;
		v = 10u + (uint32_t)k; i++;
	}
	for (; i < 7; i++) { if (l[i] == ' ' && !v) continue; if (l[i] < '0' || l[i] > '9') return 0; v = v * 10 + (uint32_t)(l[i] - '0'); }
	return v;
}
static int shaped(const char *l, char n)
{
	for (int i = 0; i < 69; i++) if (!l[i] || l[i] == '\r' || l[i] == '\n') return SATSET_ERR_LENGTH;
	return l[0] == n && l[1] == ' ' ? 0 : SATSET_ERR_LINE;
}
int satset_check(const char *l1, const char *l2)
{
	int e = shaped(l1, '1'); if (e) return e;
	e = shaped(l2, '2'); if (e) return e;
	if (!check_digit_ok(l1) || !check_digit_ok(l2)) return SATSET_ERR_CHECKSUM;
	uint32_t a = satset_norad(l1), b = satset_norad(l2);
	return a && a == b ? SATSET_OK : SATSET_ERR_MISMATCH;
}

double satset_epoch(const char *l)
{
	int yy = (l[18] - '0') * 10 + (l[19] - '0');
	double day = 0, f = 0.1; int i = 20;
	for (; i < 23; i++) day = day * 10 + (l[i] - '0');
	if (l[i] == '.') for (i++; i < 32 && l[i] >= '0' && l[i] <= '9'; i++, f /= 10) day += (l[i] - '0') * f;
	return (yy >= 57 ? 1900 + yy : 2000 + yy) * 1000.0 + day;
}
void satset_blank(uint8_t *s) { memset(s, 0xFF, 4096); memcpy(s, "WXTL", 4); s[4] = s[5] = s[6] = s[7] = 0; s[8] = SATSET_REC; s[9] = s[10] = s[11] = 0; memset(s + 12, 0xFF, 4); }
int satset_count(const uint8_t *s)
{
	if (memcmp(s, "WXTL", 4) || s[8] != SATSET_REC) return -1;
	int n = s[4] | s[5] << 8;
	return n <= (4096 - 16) / SATSET_REC ? n : -1;
}
static uint8_t *at(uint8_t *s, int i) { return s + 16 + SATSET_REC * i; }
static int same_name(const uint8_t *rec, const char *name)	// as stored: 15 characters at most
{
	for (int k = 0; k < 15; k++) { char a = (char)rec[k], b = name[k]; if (a == (char)0xFF) a = 0; if (a != b) return 0; if (!a) return 1; }
	return 1;
}
int satset_find(const uint8_t *s, uint32_t norad, const char *name)
{
	int n = satset_count(s);
	for (int i = 0; norad && i < n; i++) { char l1[71]; memcpy(l1, s + 16 + SATSET_REC * i + 16, 70); l1[70] = 0; if (satset_norad(l1) == norad && same_name(s + 16 + SATSET_REC * i, name)) return i; }
	return -1;
}
static void put_str(uint8_t *d, const char *s, int n) { memset(d, 0, (size_t)n); for (int i = 0; i < n && s[i]; i++) d[i] = (uint8_t)s[i]; }
static void le(uint8_t *d, uint32_t v, int n) { for (int i = 0; i < n; i++) d[i] = (uint8_t)(v >> (8 * i)); }
void satset_rec(uint8_t *r, const char *name, const char *l1, const char *l2, uint32_t down, uint32_t up, uint16_t tone, const char *note)
{
	memset(r, 0, SATSET_REC);
	put_str(r, name, 15); memcpy(r + 16, l1, 69); memcpy(r + 86, l2, 69);
	le(r + 156, down, 4); le(r + 160, up, 4); le(r + 164, tone, 2); put_str(r + 166, note, 10);
}
int satset_put(uint8_t *s, const uint8_t *rec)
{
	int n = satset_count(s); if (n < 0) return 0;
	char l1[71]; memcpy(l1, rec + 16, 70); l1[70] = 0;
	int i = satset_find(s, satset_norad(l1), (const char *)rec);
	if (i < 0) { if (n >= SATSET_MAX) return 0; i = n; s[4] = (uint8_t)(n + 1); s[5] = (uint8_t)((n + 1) >> 8); }
	memcpy(at(s, i), rec, SATSET_REC);
	return 1;
}
int satset_del(uint8_t *s, int i)
{
	int n = satset_count(s); if (i < 0 || i >= n) return 0;
	memmove(at(s, i), at(s, i + 1), (size_t)SATSET_REC * (size_t)(n - 1 - i));
	memset(at(s, n - 1), 0xFF, SATSET_REC);
	s[4] = (uint8_t)(n - 1); s[5] = (uint8_t)((n - 1) >> 8);
	return 1;
}
