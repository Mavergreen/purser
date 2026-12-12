#ifndef PURSER_H
#define PURSER_H

#include <stddef.h>
#include <stdint.h>

#define PUR_MAX_PROVIDERS 16
#define PUR_MAX_WINDOWS 8
#define PUR_MAX_BARS PUR_MAX_PROVIDERS
#define PUR_ICON_HEIGHT 36
#define PUR_MAX_ICON_WIDTH (4 + PUR_MAX_BARS * 10 + (PUR_MAX_BARS - 1) * 4 + 4)

typedef enum {
  PUR_OK = 0,
  PUR_CHECKING,
  PUR_ERROR,
  PUR_TIMEOUT,
  PUR_UNEXPECTED
} pur_status;

typedef struct {
  char label[64];
  int has_percent;
  double used;
  int64_t resets_at;
  char detail[96];
} pur_window;

typedef struct {
  char name[64];
  int has_remaining;
  double remaining;
  int nwindows;
  pur_window windows[PUR_MAX_WINDOWS];
} pur_usage;

typedef struct {
  pur_status status;
  char name[64];
  char message[160];
  pur_usage usage;
} pur_provider_result;

typedef struct {
  pur_usage last;
  int has_last;
  int64_t last_success, last_fetch_start;
  int last_fetch_interactive;
  pur_status status;
  char message[160];
  int fetching;
} pur_state;

typedef struct {
  char id[64];
  char path[1024];
} pur_discovered;

typedef enum {
  PUR_RESET_NONE,
  PUR_RESET_PAST,
  PUR_RESET_TODAY,
  PUR_RESET_THIS_WEEK,
  PUR_RESET_LATER
} pur_reset_form;

typedef struct {
  double remaining;
  int stale;
} pur_bar;

typedef enum {
  PUR_ROW_SERVICE_HEADER,
  PUR_ROW_INFO,
  PUR_ROW_SEPARATOR,
  PUR_ROW_SERVICES_MENU,
  PUR_ROW_CHECK_FOR_UPDATES,
  PUR_ROW_QUIT
} pur_row_kind;

typedef struct {
  pur_row_kind kind;
  char title[192];
  int enabled;
  int indented;
  int provider_index;
  double remaining;
  int stale;
} pur_row;

typedef struct {
  const char *id;
  const char *display_name;
  int enabled;
  const pur_state *state;
  const char *const *reset_texts;
} pur_menu_provider;

double pur_clamp_percent(double v);
int pur_read_file(const char *path, char **buf, size_t *len);
void pur_title_case_id(const char *id, char *buf, size_t n);

int64_t pur_parse_iso8601(const char *s);
void pur_parse_provider_output(const char *body, size_t len, pur_provider_result *out);

int pur_discover_providers(const char *const *dirs, int ndirs, pur_discovered *out, int max);
void pur_run_provider(const char *path, int interactive, const char *app_version, int timeout_s,
                      pur_provider_result *out);

void pur_state_init(pur_state *s);
int pur_begin_fetch(pur_state *s, int interactive, int64_t now);
void pur_finish_fetch(pur_state *s, const pur_provider_result *res, int64_t now);
int pur_is_stale(const pur_state *s, int64_t now);
double pur_state_remaining(const pur_state *s);
int pur_should_fetch_on_menu_open(const pur_state *s, int64_t now);
pur_reset_form pur_reset_form_for(int64_t resets_at, int64_t now);

int pur_window_line(const pur_window *w, int64_t now, const char *reset_text, char *buf, size_t n);
int pur_updated_line(const pur_state *s, int64_t now, char *buf, size_t n);
int pur_status_line(const pur_state *s, char *buf, size_t n);
int pur_menu_rows(const pur_menu_provider *providers, int nproviders, int64_t now, pur_row *rows, int max);
int pur_tooltip_text(const pur_menu_provider *providers, int nproviders, int64_t now, char *buf, size_t n);

void pur_icon_capsule_alpha(double remaining, int stale, uint8_t out[36 * 36]);
void pur_icon_bars_size(int count, int *out_w, int *out_h);
void pur_icon_bars_alpha(const pur_bar *bars, int count, int *out_w, int *out_h, uint8_t *out);

#endif
