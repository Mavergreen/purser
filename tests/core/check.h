#ifndef CHECK_H
#define CHECK_H

#include <math.h>
#include <stdio.h>
#include <string.h>

extern int check_failures;
extern const char *check_fixtures_dir;

char *fixture(const char *rel, size_t *len);

#define CHECK(cond)                                                         \
  do {                                                                      \
    if (!(cond)) {                                                          \
      fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond);     \
      check_failures++;                                                     \
    }                                                                       \
  } while (0)

#define CHECK_STR(a, b)                                                                     \
  do {                                                                                      \
    const char *check_a_ = (a), *check_b_ = (b);                                            \
    if (!check_a_ || !check_b_ || strcmp(check_a_, check_b_) != 0) {                        \
      fprintf(stderr, "%s:%d: CHECK_STR(%s, %s): \"%s\" != \"%s\"\n", __FILE__, __LINE__, #a, \
              #b, check_a_ ? check_a_ : "(null)", check_b_ ? check_b_ : "(null)");           \
      check_failures++;                                                                     \
    }                                                                                       \
  } while (0)

#define CHECK_INT(a, b)                                                                  \
  do {                                                                                   \
    long long check_a_ = (long long)(a), check_b_ = (long long)(b);                      \
    if (check_a_ != check_b_) {                                                          \
      fprintf(stderr, "%s:%d: CHECK_INT(%s, %s): %lld != %lld\n", __FILE__, __LINE__, #a, \
              #b, check_a_, check_b_);                                                   \
      check_failures++;                                                                  \
    }                                                                                    \
  } while (0)

#define CHECK_NEAR(a, b, eps)                                                             \
  do {                                                                                    \
    double check_a_ = (a), check_b_ = (b);                                                \
    if (!(fabs(check_a_ - check_b_) <= (eps))) {                                          \
      fprintf(stderr, "%s:%d: CHECK_NEAR(%s, %s): %g != %g\n", __FILE__, __LINE__, #a, #b, \
              check_a_, check_b_);                                                        \
      check_failures++;                                                                   \
    }                                                                                     \
  } while (0)

#endif
