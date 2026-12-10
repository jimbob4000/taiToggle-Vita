/* Reading a taiHEN config.txt and turning plugin lines on or off. The only
 * edit is a leading '#': added to switch a line off, removed (with any
 * spaces after it) to switch it on. Every other byte stays as it was.
 * Pure functions (no file access), so the host tests can run them. */
#ifndef PM_TAICFG_H
#define PM_TAICFG_H
#include <stddef.h>

#define TAI_MAX_SIZE  (64 * 1024)
#define TAI_MAX_PLUGINS 256

enum {
  TAI_OK = 0,
  TAI_NOT_TEXT,     /* NUL bytes or other binary data */
  TAI_TOO_BIG,
  TAI_NO_ROOM,      /* the output buffer is too small */
  TAI_BAD_LINE,     /* a change names a line that is not a plugin line */
};

const char *tai_error_text(int code);

/* Checks the file is something we may edit: plain text, not too big. */
int tai_check(const char *in, size_t n);

typedef struct {
  size_t start;        /* byte offset of the line: its id for tai_apply */
  int enabled;         /* 1: active line; 0: "#path" or "# path" */
  int kernel;          /* the file is a .skprx */
  int section_kernel;  /* under *KERNEL */
  int essential;       /* tai_essential(path) */
  int listed;          /* shown to the user (see tai_list) */
  char path[160];      /* e.g. ur0:tai/shellbat.suprx */
  char section[40];    /* e.g. *main, *KERNEL, *NPXS10015; "" before any */
} Plugin;

/* Every plugin line in file order: active lines and commented-out lines
 * whose text after the '#' is one plugin path. listed is 0 for switched-off
 * lines that should not be switched on: a kernel plugin outside *KERNEL (or
 * a user one under it), or a path already active in the same section.
 * Essential plugins are listed, but can't be changed (tai_apply refuses).
 * Returns the count (at most max). */
int tai_list(const char *in, size_t n, Plugin *out, int max);

/* One row of the list. An essential plugin listed in several sections (as
 * henkaku.suprx is, in *main, *NPXS10015 and *NPXS10016) is one row, since
 * it can't be switched anyway; any other plugin has a row per line, so each
 * row is exactly one line of the file. */
typedef struct {
  int plugin;          /* index of its (first) line in the tai_list output */
  int lines;           /* how many lines it stands for */
  char sections[120];  /* "*main" or "*main, *NPXS10015, ..." */
} Row;

/* The rows for the listed plugins, in file order: essential lines with the
 * same path (case ignored) and state merged into the first. Returns the
 * count (at most max). */
int tai_rows(const Plugin *pl, int n, Row *rows, int max);

/* 1 if the plugin must not be switched on or off from the app: HENkaku
 * and taiHEN, storage drivers, and the compatibility pack. */
int tai_essential(const char *path);

/* A wanted state for one line (start as given by tai_list). */
typedef struct {
  size_t start;
  int enable;
} Change;

/* out = in with each change made: '#' added before a line switched off,
 * '#' and the spaces after it removed from a line switched on. A change to
 * a line already in that state does nothing. TAI_BAD_LINE if a change names
 * a line that is not a plugin line, or an essential plugin's line. */
int tai_apply(const char *in, size_t n, const Change *ch, int nch, char *out, size_t cap, size_t *outn);

/* 1 if a and b have the same lines and line breaks, and every line that
 * differs is a plugin line that differs only in its leading '#': the check
 * after writing that nothing else changed. */
int tai_only_toggles(const char *a, size_t an, const char *b, size_t bn);

/* The file name of a path ("ur0:tai/x.suprx" -> "x.suprx"). */
const char *tai_basename(const char *path);

#endif
