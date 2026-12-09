#include <stdio.h>
#include <stdlib.h>

#include "purser.h"

const char *pur_provider_name(pur_provider p) { return p == PUR_CODEX ? "Codex" : "Claude"; }

const char *pur_provider_company(pur_provider p) { return p == PUR_CODEX ? "OpenAI" : "Anthropic"; }

const char *pur_provider_cli(pur_provider p) { return p == PUR_CODEX ? "codex" : "claude"; }

double pur_clamp_percent(double v) {
  if (!(v >= 0)) return 0;
  if (v > 100) return 100;
  return v;
}

int pur_read_file(const char *path, char **buf, size_t *len) {
  FILE *f = fopen(path, "rb");
  char *b = NULL;
  size_t cap = 0, n = 0, got;
  if (!f) return -1;
  for (;;) {
    if (n + 4096 + 1 > cap) {
      char *nb;
      cap = cap ? cap * 2 : 8192;
      nb = realloc(b, cap);
      if (!nb) {
        free(b);
        fclose(f);
        return -1;
      }
      b = nb;
    }
    got = fread(b + n, 1, cap - n - 1, f);
    n += got;
    if (got == 0) break;
  }
  if (ferror(f)) {
    free(b);
    fclose(f);
    return -1;
  }
  fclose(f);
  b[n] = '\0';
  *buf = b;
  *len = n;
  return 0;
}
