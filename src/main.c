/* taiToggle: lists the plugins in the tai config and switches each on or
 * off. File rules:
 *  - The only edit is a leading '#' on a plugin line (taicfg.c); every
 *    other byte of the file stays as it was.
 *  - A backup (config_taiToggle_backup.txt, next to the config) is written and
 *    checked first; the new file is written to a temp file, compared,
 *    renamed over, read back and checked; on a failed check the original
 *    is put back.
 *  - Essential plugins (HENkaku, taiHEN, storage, compatibility pack) are
 *    shown without a checkbox and never changed.
 * Test mode: if ux0:data/taiToggle/test exists, the tai config is
 * ux0:data/taiToggle/taitest/config.txt (a copy), never the real one. */
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <vita2d.h>

#include "taicfg.h"

#ifndef APP_VERSION
#error "APP_VERSION comes from the VERSION file: build with build.sh"
#endif

#define DATA_DIR   "ux0:data/taiToggle"
#define TEST_FLAG  DATA_DIR "/test"
#define TEST_DIR   DATA_DIR "/taitest"
#define APP_TITLE  "taiToggle"

/* ------------------------------------------------------------- drawing */

#define W 960
#define H 544
/* The same dark look as the Return to Launcher companion app. */
#define C_BG      RGBA8(24, 26, 31, 255)
#define C_FOOT    RGBA8(31, 34, 41, 255)
#define C_SEL     RGBA8(44, 49, 60, 255)
#define C_LINE    RGBA8(46, 50, 60, 255)
#define C_ACCENT  RGBA8(0, 112, 209, 255)
#define C_WHITE   RGBA8(236, 238, 242, 255)
#define C_GREY    RGBA8(140, 148, 160, 255)   /* values, hints */
#define C_OFF     RGBA8(128, 134, 146, 255)   /* an unticked name */
#define C_OFF_BOX RGBA8(84, 90, 102, 255)     /* an unticked box */
#define C_OFF_ID  RGBA8(92, 98, 110, 255)     /* an unticked title ID */
#define C_ON_ID   RGBA8(170, 178, 190, 255)
#define C_DIM     C_OFF_ID
#define C_YELLOW  RGBA8(255, 206, 84, 255)
#define C_GREEN   RGBA8(76, 196, 120, 255)
#define C_SHADE   RGBA8(0, 0, 0, 170)
#define C_BOX     C_SEL

#define HEADER_H  55
#define FOOTER_H  46
#define ROW_H     42
#define LIST_Y    62
#define ROWS      ((H - LIST_Y - FOOTER_H) / ROW_H)
#define BASE      27     /* text baseline within a row */
/* The system font is a bitmap font: drawn at its own size (1.0) it is
 * sharp; any other scale blurs it. */
#define TEXT_S    1.0f
#define SMALL_S   1.0f

static vita2d_pgf *font;

static void text(int x, int y, unsigned color, float scale, const char *s) {
  vita2d_pgf_draw_text(font, x, y, color, scale, s);
}
static int text_w(float scale, const char *s) {
  return vita2d_pgf_text_width(font, scale, s);
}

/* s cut (with "...") to fit max_w pixels, never splitting a UTF-8 character */
static const char *fit(const char *s, float scale, int max_w) {
  static char buf[256];
  if (text_w(scale, s) <= max_w)
    return s;
  snprintf(buf, sizeof(buf), "%s", s);
  size_t n = strlen(buf);
  while (n) {
    n--;
    while (n && ((unsigned char)buf[n] & 0xC0) == 0x80)
      n--;
    buf[n] = 0;
    static char t[264];
    snprintf(t, sizeof(t), "%s...", buf);
    if (text_w(scale, t) <= max_w)
      return t;
  }
  return "...";
}

static void thick_line(float x0, float y0, float x1, float y1, unsigned c) {
  vita2d_draw_line(x0, y0, x1, y1, c);
  vita2d_draw_line(x0 + 1, y0, x1 + 1, y1, c);
  vita2d_draw_line(x0, y0 + 1, x1, y1 + 1, c);
}

enum { B_CROSS, B_CIRCLE, B_TRIANGLE, B_SQUARE, B_LR };

/* A white button disc with its symbol, centred at (x, y). */
static void glyph(int x, int y, int b) {
  vita2d_draw_fill_circle(x, y, 11, C_WHITE);
  unsigned c = C_FOOT;
  switch (b) {
  case B_CROSS:
    thick_line(x - 5, y - 5, x + 5, y + 5, c);
    thick_line(x - 5, y + 5, x + 5, y - 5, c);
    break;
  case B_CIRCLE:
    vita2d_draw_fill_circle(x, y, 7, c);
    vita2d_draw_fill_circle(x, y, 4, C_WHITE);
    break;
  case B_TRIANGLE:
    thick_line(x, y - 6, x - 6, y + 4, c);
    thick_line(x, y - 6, x + 6, y + 4, c);
    thick_line(x - 6, y + 4, x + 6, y + 4, c);
    break;
  case B_SQUARE:
    thick_line(x - 5, y - 5, x + 5, y - 5, c);
    thick_line(x + 5, y - 5, x + 5, y + 5, c);
    thick_line(x + 5, y + 5, x - 5, y + 5, c);
    thick_line(x - 5, y + 5, x - 5, y - 5, c);
    break;
  case B_LR: /* left/right arrows */
    thick_line(x - 7, y, x - 2, y - 5, c);
    thick_line(x - 7, y, x - 2, y + 5, c);
    thick_line(x + 7, y, x + 2, y - 5, c);
    thick_line(x + 7, y, x + 2, y + 5, c);
    break;
  }
}

static void header(const char *title, const char *right) {
  text(24, 36, C_WHITE, TEXT_S, title);
  if (right)
    text(W - 24 - text_w(SMALL_S, right), 36, C_GREY, SMALL_S, right);
  vita2d_draw_rectangle(0, HEADER_H - 1, W, 1, C_LINE);
}

/* The footer: optional left text, and button hints right-aligned. */
typedef struct {
  int button;
  const char *label;
} Hint;

static void footer(const char *left, const Hint *hints, int n) {
  vita2d_draw_rectangle(0, H - FOOTER_H, W, FOOTER_H, C_FOOT);
  vita2d_draw_rectangle(0, H - FOOTER_H, W, 1, C_LINE);
  if (left)
    text(24, H - 16, C_GREY, TEXT_S, left);
  int x = W - 20;
  for (int i = n - 1; i >= 0; i--) {
    x -= text_w(TEXT_S, hints[i].label);
    text(x, H - 16, C_WHITE, TEXT_S, hints[i].label);
    x -= 18;
    glyph(x, H - 23, hints[i].button);
    x -= 30;
  }
}

/* Row i of the list: the highlight with its accent bar, or a thin line
 * under it (none next to the highlight). sel = the highlighted row. */
static void row_bg(int i, int sel) {
  int y = LIST_Y + i * ROW_H;
  if (i == sel) {
    vita2d_draw_rectangle(12, y, W - 24, ROW_H - 4, C_SEL);
    vita2d_draw_rectangle(12, y, 5, ROW_H - 4, C_ACCENT);
  } else if (i + 1 != sel) {
    vita2d_draw_rectangle(34, y + ROW_H - 2, W - 58, 1, C_LINE); /* to W - 24, the text's right edge */
  }
}

static void outline(int x, int y, int w, int h, unsigned c) {
  vita2d_draw_rectangle(x, y, w, 2, c);
  vita2d_draw_rectangle(x, y + h - 2, w, 2, c);
  vita2d_draw_rectangle(x, y, 2, h, c);
  vita2d_draw_rectangle(x + w - 2, y, 2, h, c);
}

static void checkbox(int x, int y, int on, int bright) {
  outline(x, y, 18, 18, bright ? C_WHITE : C_OFF_BOX);
  if (on)
    vita2d_draw_rectangle(x + 4, y + 4, 10, 10, C_ACCENT);
}

static void frame_begin(void) {
  vita2d_start_drawing();
  vita2d_clear_screen();
}
static void frame_end(void) {
  vita2d_end_drawing();
  vita2d_swap_buffers();
}

/* --------------------------------------------------------------- input */

static unsigned pad_prev;
static unsigned held_since[32];

/* The left stick pushed up or down counts as the D-pad (dead zone around
 * the centre, 128); pushed far, the list moves twice as fast. */
#define STICK_DEAD 60
#define STICK_FAST 110
static int stick_fast;

/* Buttons newly pressed, plus Up/Down/Left/Right/L/R repeating when held. */
static unsigned read_pad(void) {
  SceCtrlData pad;
  memset(&pad, 0, sizeof(pad));
  sceCtrlPeekBufferPositive(0, &pad, 1);
  unsigned now = pad.buttons;
  int dy = (int)pad.ly - 128;
  if (dy < -STICK_DEAD)
    now |= SCE_CTRL_UP;
  else if (dy > STICK_DEAD)
    now |= SCE_CTRL_DOWN;
  stick_fast = dy < -STICK_FAST || dy > STICK_FAST;
  unsigned pressed = now & ~pad_prev;
  unsigned t = (unsigned)(sceKernelGetProcessTimeWide() / 1000);
  static const unsigned rep = SCE_CTRL_UP | SCE_CTRL_DOWN | SCE_CTRL_LEFT | SCE_CTRL_RIGHT |
                              SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER;
  for (int b = 0; b < 32; b++) {
    unsigned m = 1u << b;
    if (!(rep & m))
      continue;
    if (pressed & m) {
      held_since[b] = t;
    } else if ((now & m) && t - held_since[b] > 400) {
      pressed |= m;
      /* then every 70 ms, or 35 ms with the stick pushed far */
      held_since[b] = t - 400 + (stick_fast && (m & (SCE_CTRL_UP | SCE_CTRL_DOWN)) ? 35 : 70);
    }
  }
  pad_prev = now;
  return pressed;
}

/* --------------------------------------------------------------- files */

static int exists(const char *p) {
  SceIoStat st;
  return sceIoGetstat(p, &st) >= 0;
}

/* Reads a whole file (at most max bytes) into a malloc'd, NUL-ended buffer. */
static char *read_file(const char *path, size_t max, size_t *n) {
  *n = 0;
  SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
  if (fd < 0)
    return NULL;
  SceOff size = sceIoLseek(fd, 0, SCE_SEEK_END);
  sceIoLseek(fd, 0, SCE_SEEK_SET);
  if (size < 0 || (size_t)size > max) {
    sceIoClose(fd);
    return NULL;
  }
  char *buf = malloc((size_t)size + 1);
  if (!buf) {
    sceIoClose(fd);
    return NULL;
  }
  size_t got = 0;
  while (got < (size_t)size) {
    int r = sceIoRead(fd, buf + got, (SceSize)((size_t)size - got));
    if (r <= 0)
      break;
    got += (size_t)r;
  }
  sceIoClose(fd);
  if (got != (size_t)size) {
    free(buf);
    return NULL;
  }
  buf[got] = 0;
  *n = got;
  return buf;
}

static int write_raw(const char *path, const void *buf, size_t n) {
  SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
  if (fd < 0)
    return 0;
  size_t done = 0;
  while (done < n) {
    int r = sceIoWrite(fd, (const char *)buf + done, (SceSize)(n - done));
    if (r <= 0)
      break;
    done += (size_t)r;
  }
  sceIoClose(fd);
  return done == n;
}

static int file_equals(const char *path, const void *buf, size_t n) {
  size_t got;
  char *b = read_file(path, n + 1, &got);
  int same = b && got == n && memcmp(b, buf, n) == 0;
  free(b);
  return same;
}

/* path.tmp written and checked, then renamed over path, then checked. */
static int write_safe(const char *path, const void *buf, size_t n) {
  char tmp[256];
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  if (!write_raw(tmp, buf, n) || !file_equals(tmp, buf, n)) {
    sceIoRemove(tmp);
    return 0;
  }
  if (exists(path) && sceIoRemove(path) < 0) {
    sceIoRemove(tmp);
    return 0;
  }
  if (sceIoRename(tmp, path) < 0)
    return 0;
  return file_equals(path, buf, n);
}


/* ------------------------------------------------------------- dialogs */

/* msg split on '\n' (blank lines kept) and word-wrapped to the box. */
#define BOX_TEXT_W (W - 220)
static char wrapped[24][200];

static int wrap(const char *msg) {
  int n = 0;
  const char *p = msg;
  while (*p && n < 24) {
    const char *e = strchr(p, '\n');
    size_t len = e ? (size_t)(e - p) : strlen(p);
    char line[400];
    snprintf(line, sizeof(line), "%.*s", (int)len, p);
    char *s = line;
    do {
      /* the longest run of words that fits */
      size_t cut = strlen(s), best = 0;
      char save;
      for (size_t i = 0; i <= cut; i++) {
        if (s[i] != ' ' && s[i] != 0)
          continue;
        save = s[i];
        s[i] = 0;
        int fits = text_w(SMALL_S, s) <= BOX_TEXT_W;
        s[i] = save;
        if (!fits)
          break;
        best = i;
      }
      if (best == 0) /* one word too long: cut it */
        best = cut;
      snprintf(wrapped[n], sizeof(wrapped[n]), "%.*s", (int)best, s);
      n++;
      s += best;
      while (*s == ' ')
        s++;
    } while (*s && n < 24);
    p = e ? e + 1 : p + len;
  }
  return n;
}

static void draw_box_text(int lines, int y0) {
  for (int i = 0; i < lines; i++)
    text(110, y0 + i * 28, C_WHITE, SMALL_S, fit(wrapped[i], SMALL_S, BOX_TEXT_W));
}

/* Shows msg over the last screen; returns 1 for Cross, 0 for Circle. */
static int dialog(void (*under)(void), const char *msg, int ask) {
  for (;;) {
    unsigned b = read_pad();
    frame_begin();
    if (under)
      under();
    vita2d_draw_rectangle(0, 0, W, H, C_SHADE);
    int lines = wrap(msg);
    int bh = lines * 28 + 90;
    int by = (H - bh) / 2;
    vita2d_draw_rectangle(90, by, W - 180, bh, C_BOX);
    vita2d_draw_rectangle(90, by, W - 180, 4, C_ACCENT);
    draw_box_text(lines, by + 40);
    int y = by + bh - 26;
    if (ask) {
      glyph(W - 300, y - 6, B_CROSS);
      text(W - 282, y + 1, C_WHITE, SMALL_S, "Yes"); /* +1: centred on the icon, as in the footer */
      glyph(W - 200, y - 6, B_CIRCLE);
      text(W - 182, y + 1, C_WHITE, SMALL_S, "No");
    } else {
      glyph(W - 200, y - 6, B_CROSS);
      text(W - 182, y + 1, C_WHITE, SMALL_S, "OK");
    }
    frame_end();
    if (b & SCE_CTRL_CROSS)
      return 1;
    if (ask && (b & SCE_CTRL_CIRCLE))
      return 0;
  }
}

static void busy(const char *msg) {
  frame_begin();
  header(APP_TITLE, NULL);
  text(34, 100, C_WHITE, TEXT_S, msg);
  frame_end();
}

/* ------------------------------------------------------------- state */

static int test_mode;
static char tai_path[128];      /* the tai config taiHEN uses (or the test copy) */
static char backup_path[160];
static int reboot_needed;

static char *cfg;               /* the tai config as read (NULL: could not) */
static size_t cfg_len;
static int cfg_error;           /* TAI_* from tai_check, or -1: not readable */
static Plugin plugins[TAI_MAX_PLUGINS];
static int nplugins, locked;
static int want[TAI_MAX_PLUGINS];   /* the state chosen in the list */
static Row rows[TAI_MAX_PLUGINS];
static int nvis;                    /* rows shown */
static int sel, top;

static void find_paths(void) {
  test_mode = exists(TEST_FLAG);
  if (test_mode)
    snprintf(tai_path, sizeof(tai_path), "%s/config.txt", TEST_DIR);
  else
    snprintf(tai_path, sizeof(tai_path), "%s",
             exists("ux0:tai/config.txt") ? "ux0:tai/config.txt" : "ur0:tai/config.txt");
  snprintf(backup_path, sizeof(backup_path), "%.*sconfig_taiToggle_backup.txt",
           (int)(strrchr(tai_path, '/') - tai_path + 1), tai_path);
}

/* The list is shown by file name (A to Z, case ignored); the same file in
 * two sections stays in file order. The file itself is not reordered. */
static int by_name(const void *a, const void *b) {
  int x = ((const Row *)a)->plugin, y = ((const Row *)b)->plugin;
  int c = strcasecmp(tai_basename(plugins[x].path), tai_basename(plugins[y].path));
  return c ? c : x - y;
}

static void load_config(void) {
  free(cfg);
  cfg = read_file(tai_path, TAI_MAX_SIZE, &cfg_len);
  nplugins = nvis = locked = 0;
  cfg_error = cfg ? tai_check(cfg, cfg_len) : -1;
  if (cfg_error)
    return;
  nplugins = tai_list(cfg, cfg_len, plugins, TAI_MAX_PLUGINS);
  for (int i = 0; i < nplugins; i++)
    want[i] = plugins[i].enabled;
  nvis = tai_rows(plugins, nplugins, rows, TAI_MAX_PLUGINS);
  for (int r = 0; r < nvis; r++)
    locked += plugins[rows[r].plugin].essential;
  qsort(rows, (size_t)nvis, sizeof(rows[0]), by_name);
  if (sel >= nvis)
    sel = nvis ? nvis - 1 : 0;
  if (top > sel)
    top = sel;
}

static int changes(void) {
  int c = 0;
  for (int i = 0; i < nplugins; i++)
    c += want[i] != plugins[i].enabled;
  return c;
}

/* What a section means, for the info box. */
static void section_meaning(const char *s, char *out, size_t cap) {
  if (!s[0])
    snprintf(out, cap, "Not under any section: taiHEN ignores it.");
  else if (!strcasecmp(s, "*KERNEL"))
    snprintf(out, cap, "%s: kernel plugins, loaded once when the Vita starts.", s);
  else if (!strcasecmp(s, "*main"))
    snprintf(out, cap, "%s: loaded into LiveArea (SceShell).", s);
  else if (!strcasecmp(s, "*ALL"))
    snprintf(out, cap, "%s: loaded into every app and game.", s);
  else if (!strcasecmp(s, "*NPXS10015"))
    snprintf(out, cap, "%s: loaded into the Settings app.", s);
  else if (!strcasecmp(s, "*NPXS10016"))
    snprintf(out, cap, "%s: loaded into the Settings widget.", s);
  else
    snprintf(out, cap, "%s: loaded into the app or game with title ID %s.", s, s + 1);
}

/* ------------------------------------------------------------- the list */

static void draw_list(void) {
  header(APP_TITLE, fit(tai_path, SMALL_S, 520));
  if (test_mode)
    text(24 + text_w(TEXT_S, APP_TITLE) + 24, 36, C_YELLOW, TEXT_S, "TEST MODE");
  if (cfg_error) {
    char m[200];
    snprintf(m, sizeof(m), "%s", cfg_error < 0 ? "Could not read the tai config." : tai_error_text(cfg_error));
    text(34, LIST_Y + BASE, C_YELLOW, TEXT_S, m);
    text(34, LIST_Y + BASE + 30, C_GREY, TEXT_S, tai_path);
  } else if (!nvis) {
    text(34, LIST_Y + BASE, C_GREY, TEXT_S, "No plugins to manage in the tai config.");
  }
  for (int i = 0; i < ROWS && top + i < nvis; i++) {
    int r = top + i, y = LIST_Y + i * ROW_H;
    const Plugin *p = &plugins[rows[r].plugin];
    int on = want[rows[r].plugin], hl = r == sel, changed = on != p->enabled;
    row_bg(i, sel - top);
    int bright = on || hl;
    /* essential plugins: no checkbox, they can't be changed here */
    if (!p->essential)
      checkbox(34, y + 10, on, bright);
    /* right: the section, and a mark for an unsaved change */
    char right[64];
    snprintf(right, sizeof(right), "%s%s", p->essential ? (on ? "essential   " : "essential, off   ") : "",
             rows[r].sections);
    int rw = text_w(TEXT_S, right);
    text(W - 24 - rw, y + BASE, bright ? C_ON_ID : C_OFF_ID, TEXT_S, right);
    if (changed)
      vita2d_draw_fill_circle(W - 24 - rw - 16, y + BASE - 7, 5, C_YELLOW);
    /* a kernel plugin outside *KERNEL (or a user one under it) won't load */
    unsigned nc = p->kernel != p->section_kernel ? C_YELLOW : bright ? C_WHITE : C_OFF;
    text(68, y + BASE, nc, TEXT_S, fit(tai_basename(p->path), TEXT_S, W - 24 - rw - 68 - 40));
  }
  char left[96];
  int c = changes();
  if (c)
    snprintf(left, sizeof(left), "%d unsaved change%s", c, c == 1 ? "" : "s");
  else if (reboot_needed)
    snprintf(left, sizeof(left), "Saved: restart the Vita to apply");
  else
    snprintf(left, sizeof(left), "%d plugins, %d essential", nvis, locked);
  static const Hint h[] = {{B_CROSS, "On / Off"}, {B_TRIANGLE, "Details"}, {B_SQUARE, "Save"}, {B_CIRCLE, "Exit"}};
  footer(left, h, 4);
  if (c || reboot_needed) /* the footer text in yellow, drawn again on top */
    text(24, H - 16, C_YELLOW, TEXT_S, left);
  /* the version, after the footer text, for bug reports */
  text(24 + text_w(TEXT_S, left) + 28, H - 16, C_OFF_ID, TEXT_S, "v" APP_VERSION);
}

static void details(void) {
  if (!nvis)
    return;
  const Plugin *p = &plugins[rows[sel].plugin];
  /* a merged row: what each of its lines does */
  char sec[400] = "", one[160];
  for (int j = rows[sel].plugin; j < nplugins; j++) {
    const Plugin *q = &plugins[j];
    if (j != rows[sel].plugin &&
        !(rows[sel].lines > 1 && q->listed && q->essential && q->enabled == p->enabled && !strcasecmp(q->path, p->path)))
      continue;
    section_meaning(q->section, one, sizeof(one));
    size_t l = strlen(sec);
    snprintf(sec + l, sizeof(sec) - l, "%s%s", l ? "\n" : "", one);
  }
  char m[800];
  snprintf(m, sizeof(m), "%s%s\n\n%s\n%s%s\n\nIn the file: %s%s", tai_basename(p->path),
           p->essential ? "  (essential: taiToggle won't change it)" : "", p->path, sec,
           p->kernel != p->section_kernel
               ? (p->kernel ? "\nA kernel plugin (.skprx) only loads under *KERNEL."
                            : "\nA user plugin (.suprx) does not load under *KERNEL.")
               : "",
           p->enabled ? "on" : "off (#)",
           want[rows[sel].plugin] != p->enabled ? (want[rows[sel].plugin] ? ", will be switched on" : ", will be switched off") : "");
  dialog(draw_list, m, 0);
}

/* ------------------------------------------------------------- saving */

/* Writes the chosen states; on a failed check the original is put back.
 * msg gets the outcome. */
static int save(char *msg, size_t msz) {
  size_t n;
  char *in = read_file(tai_path, TAI_MAX_SIZE, &n);
  if (!in) {
    snprintf(msg, msz, "Could not read %s.\nNothing was changed.", tai_path);
    return 0;
  }
  if (n != cfg_len || memcmp(in, cfg, n) != 0) {
    snprintf(msg, msz, "%s was changed by something else while the app was open.\n"
                       "Nothing was changed: check the list again.", tai_path);
    free(in);
    return 0;
  }
  Change ch[TAI_MAX_PLUGINS];
  int nch = 0;
  for (int i = 0; i < nplugins; i++)
    if (want[i] != plugins[i].enabled)
      ch[nch++] = (Change){plugins[i].start, want[i]};
  size_t cap = n + (size_t)nch + 16, on = 0;
  char *out = malloc(cap);
  int r = !out ? TAI_NO_ROOM : tai_apply(in, n, ch, nch, out, cap, &on);
  if (r == TAI_OK && !tai_only_toggles(in, n, out, on))
    r = TAI_BAD_LINE;
  if (r != TAI_OK) {
    snprintf(msg, msz, "%s\nNothing was changed.", tai_error_text(r));
    free(in);
    free(out);
    return 0;
  }
  if (!write_raw(backup_path, in, n) || !file_equals(backup_path, in, n)) {
    snprintf(msg, msz, "Could not write the backup %s.\nNothing was changed.", backup_path);
    free(in);
    free(out);
    return 0;
  }
  int ok = write_safe(tai_path, out, on);
  /* read back: only those lines changed, and each is in the state chosen */
  size_t bn;
  char *back = read_file(tai_path, TAI_MAX_SIZE, &bn);
  ok = ok && back && bn == on && memcmp(back, out, on) == 0 && tai_only_toggles(in, n, back, bn);
  if (ok) {
    static Plugin after[TAI_MAX_PLUGINS];
    int na = tai_list(back, bn, after, TAI_MAX_PLUGINS);
    ok = na == nplugins;
    for (int i = 0; ok && i < na; i++)
      ok = after[i].enabled == want[i] && strcmp(after[i].path, plugins[i].path) == 0;
  }
  if (!ok) {
    int restored = write_safe(tai_path, in, n);
    snprintf(msg, msz, "Writing %s failed its check.\n%s%s", tai_path,
             restored ? "The original file was put back." : "Restore it from the backup:\n",
             restored ? "" : backup_path);
  } else {
    snprintf(msg, msz, "Saved %s\nBackup: %s", tai_path, backup_path);
  }
  free(back);
  free(in);
  free(out);
  return ok;
}

static void save_screen(void) {
  int c = changes();
  if (!c) {
    dialog(draw_list, "Nothing to save: no plugin was switched on or off.", 0);
    return;
  }
  /* the changes, at most 8 of them */
  char q[1400];
  int l = snprintf(q, sizeof(q), "Save %d change%s to %s?\n\n", c, c == 1 ? "" : "s", tai_path);
  int shown = 0;
  for (int i = 0; i < nplugins && l < (int)sizeof(q); i++) {
    if (want[i] == plugins[i].enabled)
      continue;
    if (shown++ == 8) {
      l += snprintf(q + l, sizeof(q) - (size_t)l, "and %d more\n", c - 8);
      break;
    }
    l += snprintf(q + l, sizeof(q) - (size_t)l, "%s  %s  (%s)\n", want[i] ? "On: " : "Off:",
                  tai_basename(plugins[i].path), plugins[i].section);
  }
  if (l < (int)sizeof(q))
    snprintf(q + l, sizeof(q) - (size_t)l,
             "\nA backup is saved first. Restart the Vita afterwards.\n"
             "If it does not start properly, hold L while powering on.");
  if (!dialog(draw_list, q, 1))
    return;
  busy("Saving...");
  char msg[600];
  int ok = save(msg, sizeof(msg));
  load_config(); /* the file as it is now; chosen states start from it */
  if (!ok) {
    dialog(draw_list, msg, 0);
    return;
  }
  reboot_needed = 1;
  char m[800];
  if (test_mode) {
    snprintf(m, sizeof(m), "%s\n\nTest mode: the real tai config was not changed.", msg);
    dialog(draw_list, m, 0);
    return;
  }
  snprintf(m, sizeof(m), "%s\n\nThe changes apply after a restart.\nRestart the Vita now?", msg);
  if (dialog(draw_list, m, 1))
    scePowerRequestColdReset();
}

/* ------------------------------------------------------------- main */

int main(void) {
  vita2d_init();
  vita2d_set_clear_color(C_BG);
  font = vita2d_load_default_pgf();
  sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG); /* the left stick scrolls */
  find_paths();
  load_config();
  for (;;) {
    unsigned b = read_pad();
    if (nvis) {
      if (b & SCE_CTRL_UP)
        sel = sel > 0 ? sel - 1 : nvis - 1;
      if (b & SCE_CTRL_DOWN)
        sel = sel < nvis - 1 ? sel + 1 : 0;
      if (b & SCE_CTRL_LEFT || b & SCE_CTRL_LTRIGGER)
        sel = sel - ROWS < 0 ? 0 : sel - ROWS;
      if (b & SCE_CTRL_RIGHT || b & SCE_CTRL_RTRIGGER)
        sel = sel + ROWS >= nvis ? nvis - 1 : sel + ROWS;
      if (sel < top)
        top = sel;
      if (sel >= top + ROWS)
        top = sel - ROWS + 1;
      if ((b & SCE_CTRL_CROSS) && plugins[rows[sel].plugin].essential) {
        char m[300];
        snprintf(m, sizeof(m),
                 "%s is essential: without it the Vita may not start properly, the memory card may "
                 "disappear or games may stop starting.\n\ntaiToggle won't change it. If you need to, "
                 "edit the tai config yourself.",
                 tai_basename(plugins[rows[sel].plugin].path));
        dialog(draw_list, m, 0);
      } else if (b & SCE_CTRL_CROSS) {
        want[rows[sel].plugin] = !want[rows[sel].plugin];
      }
      if (b & SCE_CTRL_TRIANGLE)
        details();
    }
    if (b & SCE_CTRL_SQUARE)
      save_screen();
    if (b & SCE_CTRL_CIRCLE) {
      int c = changes();
      char q[96];
      snprintf(q, sizeof(q), "Exit without saving %d change%s?", c, c == 1 ? "" : "s");
      if (!c || dialog(draw_list, q, 1))
        break;
    }
    frame_begin();
    draw_list();
    frame_end();
  }
  vita2d_fini();
  vita2d_free_pgf(font);
  sceKernelExitProcess(0);
  return 0;
}
