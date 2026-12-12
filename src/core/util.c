#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include "purser.h"

double pur_clamp_percent(double v) {
  if (!(v >= 0)) return 0;
  if (v > 100) return 100;
  return v;
}

void pur_title_case_id(const char *id, char *buf, size_t n) {
  size_t i = 0;
  int cap = 1;
  if (!buf || n == 0) return;
  if (!id) {
    buf[0] = '\0';
    return;
  }
  while (*id && i + 1 < n) {
    unsigned char c = (unsigned char)*id++;
    if (c == '-' || c == '_') {
      buf[i++] = ' ';
      cap = 1;
    } else if (cap) {
      buf[i++] = (char)toupper(c);
      cap = 0;
    } else {
      buf[i++] = (char)c;
    }
  }
  buf[i] = '\0';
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
