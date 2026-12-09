#include <stdlib.h>

#include "check.h"
#include "purser.h"

int check_failures;
const char *check_fixtures_dir = "tests/fixtures";

char *fixture(const char *rel, size_t *len) {
  char path[1024];
  char *buf = NULL;
  snprintf(path, sizeof path, "%s/%s", check_fixtures_dir, rel);
  if (pur_read_file(path, &buf, len) != 0) {
    fprintf(stderr, "cannot read fixture %s\n", path);
    exit(2);
  }
  return buf;
}

void run_util_tests(void);
void run_parse_tests(void);
void run_creds_tests(void);
void run_request_tests(void);
void run_state_tests(void);
void run_menu_tests(void);
void run_icon_tests(void);
void run_renew_tests(void);

int main(int argc, char **argv) {
  if (argc == 3 && strcmp(argv[1], "--fixtures") == 0) check_fixtures_dir = argv[2];
  run_util_tests();
  run_parse_tests();
  run_creds_tests();
  run_request_tests();
  run_state_tests();
  run_menu_tests();
  run_icon_tests();
  run_renew_tests();
  if (check_failures) {
    printf("core tests: %d failures\n", check_failures);
    return 1;
  }
  printf("core tests: ok\n");
  return 0;
}
