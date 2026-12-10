#include "taicfg.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

const char *tai_error_text(int code) {
  switch (code) {
  case TAI_OK: return "OK";
  case TAI_NOT_TEXT: return "The tai config is not a plain text file.";
  case TAI_TOO_BIG: return "The tai config is too big (over 64 KB).";
  case TAI_NO_ROOM: return "Out of memory.";
  case TAI_BAD_LINE: return "That line can't be changed by this app.";
  }
  return "Unknown error.";
}

/* One line: [start, end) without the line break; next = start of the next. */
typedef struct {
  size_t start, end, next;
} Line;

static int next_line(const char *in, size_t n, size_t pos, Line *l) {
  if (pos >= n)
    return 0;
  size_t e = pos;
  while (e < n && in[e] != '\n')
    e++;
  l->start = pos;
  l->next = e < n ? e + 1 : n;
  if (e > pos && in[e - 1] == '\r')
    e--;
  l->end = e;
  return 1;
}

static int space(char c) { return c == ' ' || c == '\t'; }

static void trim(const char *in, size_t *s, size_t *e) {
  while (*s < *e && space(in[*s]))
    (*s)++;
  while (*e > *s && space(in[*e - 1]))
    (*e)--;
}

static int ends_with(const char *s, size_t n, const char *suffix) {
  size_t k = strlen(suffix);
  return n >= k && strncasecmp(s + n - k, suffix, k) == 0;
}

/* [s, e) is one plugin path: "dev:..." ending .suprx or .skprx, no spaces
 * or '#'. Returns 1 for a user plugin, 2 for a kernel plugin, 0 if not. */
static int plugin_path(const char *in, size_t s, size_t e) {
  size_t colon = s;
  while (colon < e && ((in[colon] >= 'a' && in[colon] <= 'z') || (in[colon] >= 'A' && in[colon] <= 'Z') ||
                       (in[colon] >= '0' && in[colon] <= '9')))
    colon++;
  if (colon == s || colon - s > 8 || colon >= e || in[colon] != ':')
    return 0;
  for (size_t i = s; i < e; i++)
    if (space(in[i]) || in[i] == '#' || in[i] == '*')
      return 0;
  if (ends_with(in + s, e - s, ".suprx"))
    return 1;
  if (ends_with(in + s, e - s, ".skprx"))
    return 2;
  return 0;
}

typedef struct {
  int kind;        /* 0 not a plugin line, 1 user, 2 kernel */
  int enabled;
  size_t ps, pe;   /* the path */
  size_t hash;     /* offset of the '#' (switched-off lines) */
} Parsed;

static Parsed parse(const char *in, const Line *l) {
  Parsed p = {0, 0, 0, 0, 0};
  size_t s = l->start, e = l->end;
  trim(in, &s, &e);
  if (s >= e || in[s] == '*')
    return p;
  if (in[s] == '#') {
    p.hash = s;
    size_t q = s + 1;
    while (q < e && space(in[q]))
      q++;
    p.kind = plugin_path(in, q, e);
    p.ps = q;
  } else {
    p.kind = plugin_path(in, s, e);
    p.enabled = 1;
    p.ps = s;
  }
  p.pe = e;
  return p;
}

int tai_check(const char *in, size_t n) {
  if (n > TAI_MAX_SIZE)
    return TAI_TOO_BIG;
  for (size_t i = 0; i < n; i++) {
    unsigned char c = (unsigned char)in[i];
    if (c == 0 || (c < 32 && c != '\n' && c != '\r' && c != '\t'))
      return TAI_NOT_TEXT;
  }
  return TAI_OK;
}

const char *tai_basename(const char *path) {
  const char *b = path;
  for (const char *p = path; *p; p++)
    if (*p == '/' || *p == ':')
      b = p + 1;
  return b;
}

/* Plugins the app shows but won't change, so they can't be switched off by
 * mistake.
 * Matched on the file name without its extension; a trailing '*' matches
 * any ending. Confirmed with the user before release (see README). */
static const char *const essential[] = {
    /* HENkaku and taiHEN themselves */
    "henkaku", "taihen",
    /* storage drivers: without them ux0: (and maybe the tai config) vanishes */
    "storagemgr", "gamesd", "usbmc", "yamt*", "sd2vita*",
    /* the compatibility pack and DRM plugins: games stop starting */
    "0syscall6", "repatch*", "ref00d", "nonpdrm*", "nopsmdrm*",
};

int tai_essential(const char *path) {
  const char *b = tai_basename(path);
  size_t bl = strlen(b);
  const char *dot = strrchr(b, '.');
  if (dot)
    bl = (size_t)(dot - b);
  for (unsigned i = 0; i < sizeof(essential) / sizeof(essential[0]); i++) {
    const char *e = essential[i];
    size_t el = strlen(e);
    if (e[el - 1] == '*') {
      if (bl >= el - 1 && strncasecmp(b, e, el - 1) == 0)
        return 1;
    } else if (bl == el && strncasecmp(b, e, el) == 0) {
      return 1;
    }
  }
  return 0;
}

int tai_list(const char *in, size_t n, Plugin *out, int max) {
  Line l;
  int count = 0;
  char section[40] = "";
  for (size_t p = 0; next_line(in, n, p, &l) && count < max; p = l.next) {
    size_t s = l.start, e = l.end;
    trim(in, &s, &e);
    if (s < e && in[s] == '*') {
      snprintf(section, sizeof(section), "%.*s", (int)(e - s), in + s);
      continue;
    }
    Parsed q = parse(in, &l);
    if (!q.kind || q.pe - q.ps >= sizeof(out->path))
      continue;
    Plugin *pl = &out[count++];
    memset(pl, 0, sizeof(*pl));
    pl->start = l.start;
    pl->enabled = q.enabled;
    pl->kernel = q.kind == 2;
    pl->section_kernel = strcasecmp(section, "*KERNEL") == 0;
    memcpy(pl->path, in + q.ps, q.pe - q.ps);
    snprintf(pl->section, sizeof(pl->section), "%s", section);
    pl->essential = tai_essential(pl->path);
    pl->listed = pl->enabled || pl->kernel == pl->section_kernel;
  }
  /* a switched-off line whose path is active in the same section: switching
   * it on would load the plugin twice */
  for (int i = 0; i < count; i++) {
    if (out[i].enabled || !out[i].listed)
      continue;
    for (int j = 0; j < count; j++)
      if (out[j].enabled && strcmp(out[j].section, out[i].section) == 0 &&
          strcasecmp(out[j].path, out[i].path) == 0)
        out[i].listed = 0;
  }
  return count;
}

int tai_rows(const Plugin *pl, int n, Row *rows, int max) {
  int count = 0;
  for (int i = 0; i < n; i++) {
    if (!pl[i].listed)
      continue;
    const char *sec = pl[i].section[0] ? pl[i].section : "(no section)";
    int merged = 0;
    for (int r = 0; pl[i].essential && r < count && !merged; r++) {
      const Plugin *f = &pl[rows[r].plugin];
      if (f->essential && f->enabled == pl[i].enabled && strcasecmp(f->path, pl[i].path) == 0) {
        size_t l = strlen(rows[r].sections);
        snprintf(rows[r].sections + l, sizeof(rows[r].sections) - l, ", %s", sec);
        rows[r].lines++;
        merged = 1;
      }
    }
    if (merged || count == max)
      continue;
    rows[count].plugin = i;
    rows[count].lines = 1;
    snprintf(rows[count].sections, sizeof(rows[count].sections), "%s", sec);
    count++;
  }
  return count;
}

static const Change *find_change(const Change *ch, int nch, size_t start) {
  for (int i = 0; i < nch; i++)
    if (ch[i].start == start)
      return &ch[i];
  return NULL;
}

int tai_apply(const char *in, size_t n, const Change *ch, int nch, char *out, size_t cap, size_t *outn) {
  int r = tai_check(in, n);
  if (r)
    return r;
  /* every change must name a plugin line, and not an essential one */
  int found = 0;
  Line l;
  for (size_t p = 0; next_line(in, n, p, &l); p = l.next) {
    if (!find_change(ch, nch, l.start))
      continue;
    Parsed q = parse(in, &l);
    char path[160];
    if (!q.kind || q.pe - q.ps >= sizeof(path))
      continue;
    memcpy(path, in + q.ps, q.pe - q.ps);
    path[q.pe - q.ps] = 0;
    if (!tai_essential(path))
      found++;
  }
  if (found != nch)
    return TAI_BAD_LINE;
  if (cap < n + (size_t)nch)
    return TAI_NO_ROOM;
  size_t o = 0;
  for (size_t p = 0; next_line(in, n, p, &l); p = l.next) {
    const Change *c = find_change(ch, nch, l.start);
    Parsed q = parse(in, &l);
    if (c && c->enable && !q.enabled) {
      /* drop the '#' and the spaces after it */
      memcpy(out + o, in + l.start, q.hash - l.start);
      o += q.hash - l.start;
      memcpy(out + o, in + q.ps, l.next - q.ps);
      o += l.next - q.ps;
    } else if (c && !c->enable && q.enabled) {
      /* '#' right before the path, after any indent */
      memcpy(out + o, in + l.start, q.ps - l.start);
      o += q.ps - l.start;
      out[o++] = '#';
      memcpy(out + o, in + q.ps, l.next - q.ps);
      o += l.next - q.ps;
    } else {
      memcpy(out + o, in + l.start, l.next - l.start);
      o += l.next - l.start;
    }
  }
  *outn = o;
  return TAI_OK;
}

int tai_only_toggles(const char *a, size_t an, const char *b, size_t bn) {
  Line la = {0, 0, 0}, lb = {0, 0, 0};
  size_t pa = 0, pb = 0;
  for (;;) {
    int ha = next_line(a, an, pa, &la), hb = next_line(b, bn, pb, &lb);
    if (!ha || !hb)
      return ha == hb;
    /* the same line break (or none, at the end) */
    size_t ba = la.next - la.end, bb = lb.next - lb.end;
    if (ba != bb || memcmp(a + la.end, b + lb.end, ba) != 0)
      return 0;
    size_t ka = la.end - la.start, kb = lb.end - lb.start;
    if (ka != kb || memcmp(a + la.start, b + lb.start, ka) != 0) {
      Parsed qa = parse(a, &la), qb = parse(b, &lb);
      if (!qa.kind || qa.kind != qb.kind || qa.enabled == qb.enabled)
        return 0;
      /* same indent and same path */
      size_t ia = (qa.enabled ? qa.ps : qa.hash) - la.start, ib = (qb.enabled ? qb.ps : qb.hash) - lb.start;
      if (ia != ib || memcmp(a + la.start, b + lb.start, ia) != 0)
        return 0;
      if (la.end - qa.ps != lb.end - qb.ps || memcmp(a + qa.ps, b + qb.ps, la.end - qa.ps) != 0)
        return 0;
    }
    pa = la.next;
    pb = lb.next;
  }
}
