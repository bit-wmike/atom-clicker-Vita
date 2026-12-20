#include "num.h"
#include <stdio.h>
#include <string.h>

Num n_add(Num a, Num b) {
  if (a < b) { Num t = a; a = b; b = t; }
  if (n_zero(b)) return a;
  double d = b - a;
  if (d < -17) return a;
  return a + log10(1.0 + pow(10.0, d));
}

Num n_sub(Num a, Num b) {
  if (n_zero(b)) return a;
  if (b >= a) return NUM_ZERO;
  double d = b - a;
  if (d < -17) return a;
  double r = 1.0 - pow(10.0, d);
  return r <= 1e-15 ? NUM_ZERO : a + log10(r);
}

Num n_floor(Num a) {
  if (n_zero(a) || a > 15) return a;
  double v = floor(n_val(a) + 1e-9);
  return v > 0 ? log10(v) : NUM_ZERO;
}

static void group(char *b, size_t n, double v) { // 1234567 -> "1.234.567"
  char t[32];
  snprintf(t, sizeof t, "%.0f", v);
  int len = (int)strlen(t), o = 0;
  for (int i = 0; i < len && o + 2 < (int)n; i++) {
    b[o++] = t[i];
    int left = len - 1 - i;
    if (left > 0 && left % 3 == 0) b[o++] = '.';
  }
  b[o] = 0;
}

// Revolution-Idle style suffixes: K, M, B, T, Qa, Qi, Sx, Sp, Oc, No, Dc, UDc ... Vg ... Ce, continued systematically
// (Conway-Wechsler pieces; groups of 1000 illions joined with Mi, Mc, Na, Pc) so no "e" notation ever appears.
static void illion_group(char *o, size_t n, int g, int compound) { // 1..999
  static const char *U[10] = { "", "U", "D", "T", "Qa", "Qi", "Sx", "Sp", "Oc", "No" };
  static const char *T[10] = { "", "Dc", "Vg", "Tg", "Qag", "Qig", "Sxg", "Spg", "Ocg", "Nog" };
  static const char *H[10] = { "", "Ce", "DCe", "TCe", "QaCe", "QiCe", "SxCe", "SpCe", "OcCe", "NoCe" };
  static const char *SMALL[10] = { "", "M", "B", "T", "Qa", "Qi", "Sx", "Sp", "Oc", "No" };
  if (g < 10) snprintf(o, n, "%s", compound ? U[g] : SMALL[g]);
  else snprintf(o, n, "%s%s%s", U[g % 10], T[(g / 10) % 10], H[g / 100]);
}
void n_suffix(char *b, size_t n, double k) { // suffix for 10^(3k), k >= 1
  if (k < 1.5) { snprintf(b, n, "K"); return; }
  double i = k - 1; // illion index
  static const char *LV[6] = { "", "Mi", "Mc", "Na", "Pc", "Fm" };
  int grp[6], lv = 0;
  while (i >= 1 && lv < 6) { grp[lv++] = (int)fmod(i, 1000); i = floor(i / 1000); }
  b[0] = 0;
  for (int l = lv - 1; l >= 0; l--) {
    if (!grp[l]) continue;
    char t[24] = "";
    if (!(l > 0 && grp[l] == 1)) illion_group(t, sizeof t, grp[l], lv > 1);
    size_t m = strlen(b);
    snprintf(b + m, n - m, "%s%s%s", m ? "-" : "", t, LV[l]);
  }
}
// Vita 0.2.2: from 1e33 on plain scientific notation ("2,99e66"): the long suffix chains (UVg, OcDc, ...) cannot be compared
#define SCI_FROM 33
static void sci(char *b, size_t n, Num a) {
  if (a >= SCI_FROM) {
    double e = floor(a + 1e-9), m = pow(10.0, a - e);
    if (m >= 9.995) { m = 1; e += 1; }
    char ms[16];
    snprintf(ms, sizeof ms, "%.2f", m);
    for (char *p = ms; *p; p++) if (*p == '.') *p = ',';
    if (e >= 1e15) snprintf(b, n, "e%.3g", e);
    else snprintf(b, n, "%se%.0f", ms, e);
    return;
  }
  double k = floor((a + 1e-9) / 3), m = pow(10.0, a - 3 * k);
  if (a > 1e15) m = 1; // mantissa no longer meaningful in a double
  if (m >= 999.5) { m = 1; k += 1; }
  char ms[16], sf[96];
  snprintf(ms, sizeof ms, m < 10 ? "%.2f" : m < 100 ? "%.1f" : "%.0f", m);
  for (char *p = ms; *p; p++) if (*p == '.') *p = ',';
  n_suffix(sf, sizeof sf, k);
  snprintf(b, n, "%s %s", ms, sf);
}

void n_fmt(char *b, size_t n, Num a) {
  if (n_zero(a)) { snprintf(b, n, "0"); return; }
  if (a >= 6) { sci(b, n, a); return; }
  double v = n_val(a);
  if (v < 0.01) { snprintf(b, n, "0"); return; }
  if (v < 100) {
    snprintf(b, n, v < 10 ? "%.2f" : "%.1f", v);
    for (char *p = b; *p; p++) if (*p == '.') *p = ',';
    return;
  }
  group(b, n, floor(v + 1e-9));
}

void n_fmt_int(char *b, size_t n, Num a) {
  if (n_zero(a)) { snprintf(b, n, "0"); return; }
  if (a >= 6) { sci(b, n, a); return; }
  group(b, n, floor(n_val(a) + 1e-6));
}
