/* Host tests for the tai config parts of taiToggle: listing plugin
 * lines, which are listed and which are essential, switching lines on and off, and the check that
 * nothing else changed. Run: make -C test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/taicfg.h"

static int fails, total;

static void check(const char *what, int ok) {
  total++;
  if (!ok)
    fails++;
  printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
}

static Plugin pl[TAI_MAX_PLUGINS];
static char out[TAI_MAX_SIZE + TAI_MAX_PLUGINS];
static size_t outn;

static const Plugin *find(int n, const char *path, const char *section) {
  for (int i = 0; i < n; i++)
    if (!strcmp(pl[i].path, path) && !strcmp(pl[i].section, section))
      return &pl[i];
  return NULL;
}

/* Sets one line (found by path and section) to enable and checks the
 * output equals want and passes tai_only_toggles. */
static void toggle(const char *what, const char *in, const char *path, const char *section, int enable,
                   const char *want) {
  int n = tai_list(in, strlen(in), pl, TAI_MAX_PLUGINS);
  const Plugin *p = find(n, path, section);
  int ok = p != NULL;
  if (ok) {
    Change c = {p->start, enable};
    ok = tai_apply(in, strlen(in), &c, 1, out, sizeof(out), &outn) == TAI_OK;
    ok = ok && outn == strlen(want) && memcmp(out, want, outn) == 0;
    ok = ok && tai_only_toggles(in, strlen(in), out, outn);
  }
  check(what, ok);
  if (!ok)
    printf("      got:\n%.*s---\n", (int)outn, out);
}

static char *slurp(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return NULL;
  char *b = malloc(TAI_MAX_SIZE + 1);
  *n = fread(b, 1, TAI_MAX_SIZE, f);
  fclose(f);
  b[*n] = 0;
  return b;
}

static void essential_tests(void) {
  check("henkaku.suprx is essential", tai_essential("ur0:tai/henkaku.suprx"));
  check("HENKAKU.SKPRX is essential (case)", tai_essential("ur0:tai/HENKAKU.SKPRX"));
  check("taihen.skprx is essential", tai_essential("ur0:tai/taihen.skprx"));
  check("repatch_ex is essential", tai_essential("ur0:tai/repatch_ex.skprx"));
  check("reF00D is essential", tai_essential("ux0:tai/reF00D.skprx"));
  check("yamt_helper is essential", tai_essential("ur0:tai/yamt_helper.skprx"));
  check("yamt.suprx is essential", tai_essential("ur0:tai/yamt.suprx"));
  check("storagemgr is essential", tai_essential("ur0:tai/storagemgr.skprx"));
  check("gamesd is essential", tai_essential("ur0:tai/gamesd.skprx"));
  check("nonpdrm_un is essential", tai_essential("ur0:tai/nonpdrm_un.skprx"));
  check("0syscall6 is essential", tai_essential("ur0:tai/0syscall6.skprx"));
  check("henkaku_extra is not (exact names stay exact)", !tai_essential("ur0:tai/henkaku_extra.suprx"));
  check("shellbat is not essential", !tai_essential("ur0:tai/shellbat.suprx"));
  check("kubridge is not essential", !tai_essential("ur0:tai/kubridge.skprx"));
  check("a folder named henkaku does not count", !tai_essential("ur0:henkaku/shellbat.suprx"));
}

static void list_tests(void) {
  size_t n;
  char *s = slurp("sample_tai_config.txt", &n);
  check("sample config read", s != NULL);
  if (!s)
    return;
  check("sample is plain text", tai_check(s, n) == TAI_OK);
  int c = tai_list(s, n, pl, TAI_MAX_PLUGINS);
  int listed = 0;
  for (int i = 0; i < c; i++)
    listed += pl[i].listed;
  /* KERNEL 10 + NPXS10015 3 + ALL 1 + main 7 + NPXS10016 1 + QoL 1 */
  check("all 23 plugin lines found", c == 23);
  const Plugin *p;
  p = find(c, "ur0:tai/kubridge.skprx", "*KERNEL");
  check("kubridge listed, on, under *KERNEL", p && p->listed && p->enabled && p->section_kernel && p->kernel);
  p = find(c, "ur0:tai/udcd_uvc.skprx", "*KERNEL");
  check("#udcd_uvc listed, off", p && p->listed && !p->enabled);
  p = find(c, "ur0:tai/henkaku.suprx", "*main");
  check("henkaku in *main listed, essential", p && p->listed && p->essential);
  p = find(c, "ur0:tai/storagemgr.skprx", "*KERNEL");
  check("storagemgr listed, essential", p && p->listed && p->essential);
  p = find(c, "ur0:tai/repatch.skprx", "*NPXS10015");
  check("off essential kernel plugin outside *KERNEL hidden", p && !p->listed);
  p = find(c, "ur0:tai/PSVshell.skprx", "*NPXS10015");
  check("off kernel plugin outside *KERNEL hidden", p && !p->listed);
  p = find(c, "ur0:tai/example_user.suprx", "*ALL");
  check("#example_user under *ALL listed", p && p->listed && !p->enabled);
  p = find(c, "ur0:tai/ftpeverywhere.suprx", "*main");
  check("'# path' (space after #) is a plugin line", p && p->listed && !p->enabled);
  check("'#path' copy of an active line in the same section hidden",
        find(c, "ur0:tai/shellbat.suprx", "*main") && !pl[(find(c, "ur0:tai/shellbat.suprx", "*main") - pl) + 1].listed);
  p = find(c, "ur0:tai/vitabright.skprx", "*NPXS10016");
  check("off kernel plugin in the QoL notes hidden", p && !p->listed);
  /* KERNEL 10, NPXS10015 1, ALL 1, main 6, NPXS10016 1 */
  check("listed count", listed == 19);
  int ok = 1;
  for (int i = 0; i < c; i++)
    ok = ok && strstr(pl[i].path, "hard-coded") == NULL;
  check("prose comments that mention a file are not plugin lines", ok);

  /* switch every listed line, then back: the file comes back byte for byte */
  Change ch[TAI_MAX_PLUGINS];
  int k = 0;
  for (int i = 0; i < c; i++)
    if (pl[i].listed && !pl[i].essential)
      ch[k++] = (Change){pl[i].start, !pl[i].enabled};
  char *mid = malloc(sizeof(out));
  size_t midn = 0;
  ok = tai_apply(s, n, ch, k, mid, sizeof(out), &midn) == TAI_OK;
  check("switch all listed lines", ok && tai_only_toggles(s, n, mid, midn));
  /* the lines are in the same order: switch each back by its new offset */
  int c3 = tai_list(s, n, pl, TAI_MAX_PLUGINS);
  static Plugin before[TAI_MAX_PLUGINS];
  memcpy(before, pl, sizeof(Plugin) * (size_t)c3);
  int c2 = tai_list(mid, midn, pl, TAI_MAX_PLUGINS);
  k = 0;
  for (int i = 0; i < c2 && i < c3; i++)
    if (before[i].listed && !before[i].essential)
      ch[k++] = (Change){pl[i].start, before[i].enabled};
  ok = c2 == c3 && tai_apply(mid, midn, ch, k, out, sizeof(out), &outn) == TAI_OK;
  /* the one difference: "# ur0:..." comes back as "#ur0:..." */
  char *want = strdup(s);
  char *sp = strstr(want, "# ur0:tai/ftpeverywhere");
  memmove(sp + 1, sp + 2, strlen(sp + 2) + 1);
  size_t wn = strlen(want);
  ok = ok && outn == wn && memcmp(out, want, wn) == 0;
  free(want);
  check("switch them back: same bytes as before (but '# path' -> '#path')", ok);
  if (!ok)
    printf("%.*s---\n", (int)outn, out);
  free(mid);
  free(s);
}

static Row rows[TAI_MAX_PLUGINS];

static void row_tests(void) {
  size_t n;
  char *s = slurp("sample_tai_config.txt", &n);
  if (!s)
    return;
  int c = tai_list(s, n, pl, TAI_MAX_PLUGINS);
  int nr = tai_rows(pl, c, rows, TAI_MAX_PLUGINS);
  /* 19 listed lines; henkaku.suprx's 3 become 1 row */
  check("rows: 17 (henkaku's three lines are one row)", nr == 17);
  int hk = 0, ok = 1;
  for (int r = 0; r < nr; r++) {
    if (!strcmp(pl[rows[r].plugin].path, "ur0:tai/henkaku.suprx")) {
      hk++;
      ok = ok && rows[r].lines == 3 && !strcmp(rows[r].sections, "*NPXS10015, *main, *NPXS10016");
    }
  }
  check("henkaku row lists its three sections in file order", hk == 1 && ok);
  ok = 1;
  for (int r = 0; r < nr; r++)
    if (!pl[rows[r].plugin].essential)
      ok = ok && rows[r].lines == 1 && !strcmp(rows[r].sections, pl[rows[r].plugin].section);
  check("switchable plugins: one row per line", ok);
  free(s);

  /* a switchable plugin in two sections stays two rows */
  const char *two = "*ALL\nur0:tai/x.suprx\n*main\nur0:tai/x.suprx\nur0:tai/henkaku.suprx\n"
                    "*NPXS10015\n#ur0:tai/henkaku.suprx\n";
  c = tai_list(two, strlen(two), pl, TAI_MAX_PLUGINS);
  nr = tai_rows(pl, c, rows, TAI_MAX_PLUGINS);
  check("switchable plugin in two sections: two rows", nr == 4 && rows[0].lines == 1 && rows[1].lines == 1);
  check("essential copies on and off are not merged", nr == 4 && rows[2].lines == 1 && rows[3].lines == 1);
  const char *cs = "*main\nur0:tai/HENKAKU.suprx\n*NPXS10016\nur0:tai/henkaku.suprx\n";
  c = tai_list(cs, strlen(cs), pl, TAI_MAX_PLUGINS);
  nr = tai_rows(pl, c, rows, TAI_MAX_PLUGINS);
  check("merge ignores case", nr == 1 && rows[0].lines == 2);
}

static void toggle_tests(void) {
  const char *cfg = "*KERNEL\nur0:tai/a.skprx\n\n*main\nur0:tai/b.suprx\n#ur0:tai/c.suprx\n# ur0:tai/d.suprx\n";
  toggle("disable adds # at the start", cfg, "ur0:tai/b.suprx", "*main", 0,
         "*KERNEL\nur0:tai/a.skprx\n\n*main\n#ur0:tai/b.suprx\n#ur0:tai/c.suprx\n# ur0:tai/d.suprx\n");
  toggle("enable removes #", cfg, "ur0:tai/c.suprx", "*main", 1,
         "*KERNEL\nur0:tai/a.skprx\n\n*main\nur0:tai/b.suprx\nur0:tai/c.suprx\n# ur0:tai/d.suprx\n");
  toggle("enable removes '# ' (taiHEN wants the path at the start)", cfg, "ur0:tai/d.suprx", "*main", 1,
         "*KERNEL\nur0:tai/a.skprx\n\n*main\nur0:tai/b.suprx\n#ur0:tai/c.suprx\nur0:tai/d.suprx\n");
  toggle("disable a kernel plugin", cfg, "ur0:tai/a.skprx", "*KERNEL", 0,
         "*KERNEL\n#ur0:tai/a.skprx\n\n*main\nur0:tai/b.suprx\n#ur0:tai/c.suprx\n# ur0:tai/d.suprx\n");
  toggle("CRLF kept", "*main\r\nur0:tai/b.suprx\r\n# x\r\n", "ur0:tai/b.suprx", "*main", 0,
         "*main\r\n#ur0:tai/b.suprx\r\n# x\r\n");
  toggle("no line break at the end", "*main\nur0:tai/b.suprx", "ur0:tai/b.suprx", "*main", 0, "*main\n#ur0:tai/b.suprx");
  toggle("enable with no line break at the end", "*main\n#ur0:tai/b.suprx", "ur0:tai/b.suprx", "*main", 1,
         "*main\nur0:tai/b.suprx");
  toggle("trailing spaces kept", "*main\nur0:tai/b.suprx  \n", "ur0:tai/b.suprx", "*main", 0, "*main\n#ur0:tai/b.suprx  \n");
  toggle("indent kept", "*main\n  ur0:tai/b.suprx\n", "ur0:tai/b.suprx", "*main", 0, "*main\n  #ur0:tai/b.suprx\n");
  toggle("UPPER-CASE extension", "*main\nux0:tai/B.SUPRX\n", "ux0:tai/B.SUPRX", "*main", 0, "*main\n#ux0:tai/B.SUPRX\n");
  toggle("already in that state: nothing changes", cfg, "ur0:tai/b.suprx", "*main", 1, cfg);

  /* refusals */
  const char *cfg2 = "*main\nur0:tai/henkaku.suprx\nur0:tai/shellbat.suprx\n";
  Change bad = {3, 0};
  check("a change on a non-plugin line refused",
        tai_apply(cfg, strlen(cfg), &bad, 1, out, sizeof(out), &outn) == TAI_BAD_LINE);
  bad.start = 0; /* "*KERNEL" */
  check("a change on a section line refused",
        tai_apply(cfg, strlen(cfg), &bad, 1, out, sizeof(out), &outn) == TAI_BAD_LINE);
  int ne = tai_list(cfg2, strlen(cfg2), pl, TAI_MAX_PLUGINS);
  Change ess = {pl[0].start, 0};
  check("essential test line found", ne == 2 && pl[0].essential && !pl[1].essential);
  check("switching off an essential plugin refused",
        tai_apply(cfg2, strlen(cfg2), &ess, 1, out, sizeof(out), &outn) == TAI_BAD_LINE);
  Change mix[2] = {{pl[1].start, 0}, {pl[0].start, 0}};
  check("a batch with an essential plugin refused whole",
        tai_apply(cfg2, strlen(cfg2), mix, 2, out, sizeof(out), &outn) == TAI_BAD_LINE);
  const char *cfg3 = "*KERNEL\n#ur0:tai/nonpdrm.skprx\n";
  tai_list(cfg3, strlen(cfg3), pl, TAI_MAX_PLUGINS);
  Change ess_on = {pl[0].start, 1};
  check("switching on an essential plugin refused",
        tai_apply(cfg3, strlen(cfg3), &ess_on, 1, out, sizeof(out), &outn) == TAI_BAD_LINE);
  const char bin[] = "*main\nur0:tai/b.suprx\n\0zz";
  check("binary refused", tai_check(bin, sizeof(bin)) == TAI_NOT_TEXT);
  check("too big refused", tai_check(cfg, TAI_MAX_SIZE + 1) == TAI_TOO_BIG);
  char small[8];
  int nn = tai_list(cfg, strlen(cfg), pl, TAI_MAX_PLUGINS);
  Change one = {pl[1].start, 0};
  (void)nn;
  check("output too small refused", tai_apply(cfg, strlen(cfg), &one, 1, small, sizeof(small), &outn) == TAI_NO_ROOM);

  /* not plugin lines */
  const char *odd = "*main\nur0:tai/readme.txt\n#ur0:tai/a.suprx # old\n# see ur0:tai/x.suprx\nur0 :tai/y.suprx\n"
                    "#*main\n#\n";
  check("non-plugin lines ignored", tai_list(odd, strlen(odd), pl, TAI_MAX_PLUGINS) == 0);
}

static void only_toggles_tests(void) {
  const char *a = "*main\nur0:tai/b.suprx\n# note\n";
  struct {
    const char *b, *what;
    int want;
  } t[] = {
      {"*main\n#ur0:tai/b.suprx\n# note\n", "one line switched off", 1},
      {"*main\nur0:tai/b.suprx\n# note\n", "same file", 1},
      {"*main\n#ur0:tai/b.suprx\n# Note\n", "a comment changed", 0},
      {"*main\n#ur0:tai/c.suprx\n# note\n", "the path changed", 0},
      {"*main\n#ur0:tai/b.suprx\n", "a line removed", 0},
      {"*main\n#ur0:tai/b.suprx\n# note\n\n", "a line added", 0},
      {"*main\r\n#ur0:tai/b.suprx\n# note\n", "a line ending changed", 0},
      {"*Main\nur0:tai/b.suprx\n# note\n", "a section renamed", 0},
      {"*main\n #ur0:tai/b.suprx\n# note\n", "indent changed", 0},
      {"*main\n# ur0:tai/b.suprx\n# note\n", "'# path' as the off form", 1},
      {"*main\nur0:tai/b.suprx\n# note", "last line break removed", 0},
  };
  for (unsigned i = 0; i < sizeof(t) / sizeof(t[0]); i++)
    check(t[i].what, tai_only_toggles(a, strlen(a), t[i].b, strlen(t[i].b)) == t[i].want);
}

int main(void) {
  essential_tests();
  list_tests();
  row_tests();
  toggle_tests();
  only_toggles_tests();
  printf("%d of %d passed\n", total - fails, total);
  return fails != 0;
}
