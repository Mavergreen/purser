#ifndef PURSER_H
#define PURSER_H

#include <stddef.h>
#include <stdint.h>

typedef enum { PUR_CLAUDE = 0, PUR_CODEX = 1 } pur_provider;

typedef enum {
  PUR_OK,
  PUR_CHECKING,
  PUR_NOT_SIGNED_IN,
  PUR_SIGN_IN_AGAIN,
  PUR_NEEDS_REFRESH,
  PUR_NO_CLAUDE,
  PUR_API_KEY_MODE,
  PUR_KEYCHAIN,
  PUR_OFFLINE,
  PUR_UNEXPECTED
} pur_status;

typedef struct {
  int present;
  double used;
  int64_t resets_at;
} pur_window;

typedef struct {
  pur_window weekly, five_hour;
} pur_usage;

typedef struct {
  char token[8192];
  char account_id[256];
  int64_t expires_at, refresh_expires_at;
} pur_credentials;

typedef struct {
  pur_usage last;
  int has_last;
  int64_t last_success, last_fetch_start, last_renew_failure;
  pur_status status;
  int fetching;
} pur_state;

typedef enum {
  PUR_RESET_NONE,
  PUR_RESET_PAST,
  PUR_RESET_TODAY,
  PUR_RESET_THIS_WEEK,
  PUR_RESET_LATER
} pur_reset_form;

#define PUR_MAX_HEADERS 6
typedef struct {
  char url[128];
  int nheaders;
  char name[PUR_MAX_HEADERS][32];
  char value[PUR_MAX_HEADERS][8300];
} pur_request;

typedef enum {
  PUR_ROW_PROVIDER,
  PUR_ROW_INFO,
  PUR_ROW_SEPARATOR,
  PUR_ROW_CHECK_FOR_UPDATES,
  PUR_ROW_QUIT
} pur_row_kind;

typedef struct {
  pur_row_kind kind;
  char title[192];
  int enabled, checked;
  pur_provider provider;
} pur_row;

const char *pur_provider_name(pur_provider p);
const char *pur_provider_company(pur_provider p);
const char *pur_provider_cli(pur_provider p);
double pur_clamp_percent(double v);
int pur_read_file(const char *path, char **buf, size_t *len);

int64_t pur_parse_iso8601(const char *s);
pur_status pur_parse_claude_usage(const char *body, size_t len, pur_usage *out);
pur_status pur_parse_codex_usage(const char *body, size_t len, pur_usage *out);

int pur_claude_credentials_path(const char *claude_config_dir, const char *home, char *buf, size_t n);
int pur_codex_auth_path(const char *codex_home, const char *home, char *buf, size_t n);
pur_status pur_read_claude_credentials(const char *json, size_t len, int64_t now, pur_credentials *out);
pur_status pur_read_codex_credentials(const char *json, size_t len, pur_credentials *out);

void pur_usage_request(pur_provider p, const pur_credentials *c, const char *app_version, pur_request *out);
pur_status pur_classify_response(pur_provider p, int transport_failed, int http_status, const char *body,
                                 size_t len);

void pur_state_init(pur_state *s);
int pur_begin_fetch(pur_state *s, int64_t now);
void pur_finish_fetch(pur_state *s, pur_status st, const pur_usage *u, int64_t now);
int pur_is_stale(const pur_state *s, int64_t now);
int pur_should_fetch_on_menu_open(const pur_state *s, int64_t now);
int pur_renewal_allowed(const pur_state *s, int64_t now);
pur_reset_form pur_reset_form_for(int64_t resets_at, int64_t now);
int pur_window_line(const char *label, const pur_window *w, int64_t now, const char *reset_text, char *buf,
                    size_t n);
int pur_updated_line(const pur_state *s, int64_t now, char *buf, size_t n);
int pur_status_line(pur_status st, pur_provider p, char *buf, size_t n);
int pur_menu_rows(pur_provider selected, const pur_state *s, int64_t now, const char *weekly_reset_text,
                  const char *five_hour_reset_text, pur_row *rows, int max);

void pur_icon_alpha(double remaining, int stale, uint8_t out[36 * 36]);

int pur_find_claude(const char *path_env, int (*is_exec)(const char *path), char *out, size_t n);
int pur_run_with_timeout(char *const argv[], const char *cwd, const char *stdin_line, double resend_every_s,
                         int timeout_s);
void pur_renew_argv(const char *claude, const char *argv[5]);

/* What to do after the CLI ran, given the status of re-reading the credentials and their expiry before and
   after. A failed re-read stops with its own status and never retries on the expiry it could not read. */
typedef enum { PUR_RENEW_RETRY, PUR_RENEW_FAILED, PUR_RENEW_STOP } pur_renew_next;
pur_renew_next pur_after_renewal(pur_status reread, int64_t before, int64_t after, pur_status *status);
extern const char *const PUR_RENEW_STDIN_LINE;

#endif
