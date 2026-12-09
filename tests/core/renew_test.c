#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <stdlib.h>
#include <sys/time.h>
#include <unistd.h>

#include "check.h"
#include "purser.h"

static const char *exec_ok;

static int stub_exec(const char *path) { return exec_ok && strstr(exec_ok, path) != NULL; }

static void find_tests(void) {
  char out[256];
  exec_ok = "/usr/local/mavergreen/bin/claude|/b/claude";
  CHECK_INT(pur_find_claude("/a:/b", stub_exec, out, sizeof out), 0);
  CHECK_STR(out, "/usr/local/mavergreen/bin/claude");
  exec_ok = "/a/claude|/b/claude";
  CHECK_INT(pur_find_claude("/a:/b", stub_exec, out, sizeof out), 0);
  CHECK_STR(out, "/a/claude");
  exec_ok = "/b/claude";
  CHECK_INT(pur_find_claude("/a:/b", stub_exec, out, sizeof out), 0);
  CHECK_STR(out, "/b/claude");
  CHECK_INT(pur_find_claude("/a::/b/", stub_exec, out, sizeof out), 0);
  CHECK_STR(out, "/b/claude");
  exec_ok = NULL;
  CHECK_INT(pur_find_claude("/a:/b", stub_exec, out, sizeof out), -1);
  CHECK_INT(pur_find_claude(NULL, stub_exec, out, sizeof out), -1);
}

static double seconds(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

static void slurp(const char *path, char *buf, size_t n) {
  char *b = NULL;
  size_t len = 0;
  buf[0] = '\0';
  if (pur_read_file(path, &b, &len) == 0) {
    snprintf(buf, n, "%s", b);
    free(b);
  }
}

static void run_tests(void) {
  char fake[1024], tmpdir[1024], out[sizeof tmpdir + 8], got[1024];
  char *argv[4];
  const char *renew[5];
  double t0;
  snprintf(fake, sizeof fake, "%s/../core/fake-claude.sh", check_fixtures_dir);
  snprintf(tmpdir, sizeof tmpdir, "%s/purser-renew-test.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
  if (!mkdtemp(tmpdir)) {
    CHECK(!"mkdtemp");
    return;
  }
  snprintf(out, sizeof out, "%s/out", tmpdir);
  setenv("FAKE_OUT", out, 1);
  argv[0] = "/bin/sh";
  argv[1] = fake;
  argv[3] = NULL;

  argv[2] = "exit3";
  CHECK_INT(pur_run_with_timeout(argv, NULL, NULL, 0, 5), 3);

  argv[2] = "sleep";
  t0 = seconds();
  CHECK_INT(pur_run_with_timeout(argv, NULL, NULL, 0, 1), -1);
  CHECK(seconds() - t0 < 3);

  argv[2] = "echo-stdin";
  CHECK_INT(pur_run_with_timeout(argv, NULL, "/status\r", 0.1, 5), 0);
  slurp(out, got, sizeof got);
  CHECK_STR(got, "/status");

  argv[2] = "pwd";
  CHECK_INT(pur_run_with_timeout(argv, "/", NULL, 0, 5), 0);
  slurp(out, got, sizeof got);
  CHECK_STR(got, "/\n");

  pur_renew_argv("/x/claude", renew);
  CHECK_STR(renew[0], "/usr/bin/script");
  CHECK_STR(renew[1], "-q");
  CHECK_STR(renew[2], "/dev/null");
  CHECK_STR(renew[3], "/x/claude");
  CHECK(renew[4] == NULL);
  CHECK_STR(PUR_RENEW_STDIN_LINE, "/status\r");

  unlink(out);
  rmdir(tmpdir);
}

static void after_renewal_tests(void) {
  pur_status st = PUR_CHECKING;
  CHECK_INT(pur_after_renewal(PUR_OK, 1000, 5000, &st), PUR_RENEW_RETRY);
  st = PUR_CHECKING;
  CHECK_INT(pur_after_renewal(PUR_OK, 1000, 1000, &st), PUR_RENEW_FAILED);
  CHECK_INT(st, PUR_NEEDS_REFRESH);
  CHECK_INT(pur_after_renewal(PUR_NEEDS_REFRESH, 1000, 1000, &st), PUR_RENEW_FAILED);
  CHECK_INT(st, PUR_NEEDS_REFRESH);
  CHECK_INT(pur_after_renewal(PUR_SIGN_IN_AGAIN, 1000, 0, &st), PUR_RENEW_STOP);
  CHECK_INT(st, PUR_SIGN_IN_AGAIN);
  /* The re-read failed: whatever its expiry holds must not decide a retry. */
  CHECK_INT(pur_after_renewal(PUR_KEYCHAIN, 1000, 999999, &st), PUR_RENEW_STOP);
  CHECK_INT(st, PUR_KEYCHAIN);
  CHECK_INT(pur_after_renewal(PUR_UNEXPECTED, 1000, 999999, &st), PUR_RENEW_STOP);
  CHECK_INT(st, PUR_UNEXPECTED);
  CHECK_INT(pur_after_renewal(PUR_NOT_SIGNED_IN, 1000, 999999, &st), PUR_RENEW_STOP);
  CHECK_INT(st, PUR_NOT_SIGNED_IN);
}

void run_renew_tests(void) {
  after_renewal_tests();
  find_tests();
  run_tests();
}
