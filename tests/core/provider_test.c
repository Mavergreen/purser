#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "check.h"
#include "purser.h"

static void write_script(const char *path, const char *body, int exec) {
  FILE *f = fopen(path, "wb");
  CHECK(f != NULL);
  if (!f) return;
  fputs(body, f);
  fclose(f);
  chmod(path, exec ? 0755 : 0644);
}

void run_provider_tests(void) {
  char tmpl[] = "/tmp/purser-prov-test-XXXXXX";
  char *root = mkdtemp(tmpl);
  char dir1[256], dir2[256], sub[512], p[1024], target[512];
  const char *dirs[2];
  pur_discovered list[8];
  pur_provider_result r;
  int n;

  CHECK(root != NULL);
  if (!root) return;

  snprintf(dir1, sizeof dir1, "%s/user", root);
  snprintf(dir2, sizeof dir2, "%s/sys", root);
  snprintf(sub, sizeof sub, "%s/subdir", dir2);
  CHECK(mkdir(dir1, 0755) == 0);
  CHECK(mkdir(dir2, 0755) == 0);
  CHECK(mkdir(sub, 0755) == 0);

  snprintf(p, sizeof p, "%s/claude", dir1);
  write_script(p, "#!/bin/sh\necho '{\"version\":1,\"name\":\"Claude User\",\"status\":\"ok\",\"remaining_percent\":75}'\n", 1);

  snprintf(p, sizeof p, "%s/claude", dir2);
  write_script(p, "#!/bin/sh\necho '{\"version\":1,\"name\":\"Claude Sys\",\"status\":\"ok\",\"remaining_percent\":10}'\n", 1);

  snprintf(p, sizeof p, "%s/codex", dir2);
  write_script(p, "#!/bin/sh\necho '{\"version\":1,\"name\":\"Codex\",\"status\":\"ok\",\"remaining_percent\":50}'\n", 1);

  snprintf(p, sizeof p, "%s/notexec", dir2);
  write_script(p, "#!/bin/sh\necho '{}'\n", 0);

  snprintf(p, sizeof p, "%s/.hidden", dir2);
  write_script(p, "#!/bin/sh\necho '{}'\n", 1);

  snprintf(target, sizeof target, "%s/real-agy", root);
  write_script(target,
               "#!/bin/sh\n"
               "printf '{\"version\":1,\"name\":\"Antigravity\",\"status\":\"ok\",\"remaining_percent\":%s,"
               "\"windows\":[{\"label\":\"Env\",\"detail\":\"p=%s i=%s v=%s\"}]}\\n' "
               "42 \"$PURSER_PROTOCOL\" \"$PURSER_INTERACTIVE\" \"$PURSER_VERSION\"\n",
               1);
  snprintf(p, sizeof p, "%s/agy", dir2);
  CHECK(symlink(target, p) == 0);

  dirs[0] = dir1;
  dirs[1] = dir2;
  n = pur_discover_providers(dirs, 2, list, 8);
  CHECK_INT(n, 3);
  CHECK_STR(list[0].id, "agy");
  CHECK_STR(list[1].id, "claude");
  CHECK_STR(list[2].id, "codex");
  /* user dir takes precedence over sys dir for duplicate IDs */
  snprintf(p, sizeof p, "%s/claude", dir1);
  CHECK_STR(list[1].path, p);

  /* Run valid provider via symlink and check env vars */
  pur_run_provider(list[0].path, 1, "20261211.1", 5, &r);
  CHECK_INT(r.status, PUR_OK);
  CHECK_STR(r.name, "Antigravity");
  CHECK_NEAR(r.usage.remaining, 42.0, 1e-9);
  CHECK_INT(r.usage.nwindows, 1);
  CHECK_STR(r.usage.windows[0].detail, "p=1 i=1 v=20261211.1");

  /* Check non-interactive env + PATH includes /usr/local/mavergreen/bin */
  snprintf(p, sizeof p, "%s/pathcheck", root);
  write_script(p,
               "#!/bin/sh\n"
               "case \":$PATH:\" in *:/usr/local/mavergreen/bin:*) ok=1 ;; *) ok=0 ;; esac\n"
               "printf '{\"version\":1,\"status\":\"ok\",\"windows\":[{\"label\":\"P\",\"detail\":\"i=%s ok=%s\"}]}\\n' "
               "\"$PURSER_INTERACTIVE\" \"$ok\"\n",
               1);
  pur_run_provider(p, 0, "1.0", 5, &r);
  CHECK_INT(r.status, PUR_OK);
  CHECK_STR(r.usage.windows[0].detail, "i=0 ok=1");

  /* Structured error JSON with non-zero exit preserves error message */
  snprintf(p, sizeof p, "%s/errjson", root);
  write_script(p, "#!/bin/sh\necho '{\"version\":1,\"status\":\"error\",\"message\":\"Run agy login\"}'\nexit 1\n", 1);
  pur_run_provider(p, 0, "1.0", 5, &r);
  CHECK_INT(r.status, PUR_ERROR);
  CHECK_STR(r.message, "Run agy login");

  /* Non-zero exit without error JSON is unexpected */
  snprintf(p, sizeof p, "%s/fail", root);
  write_script(p, "#!/bin/sh\necho '{\"version\":1,\"status\":\"ok\"}'\nexit 2\n", 1);
  pur_run_provider(p, 0, "1.0", 5, &r);
  CHECK_INT(r.status, PUR_UNEXPECTED);

  /* Hanging provider times out cleanly */
  snprintf(p, sizeof p, "%s/hang", root);
  write_script(p, "#!/bin/sh\nsleep 10\n", 1);
  pur_run_provider(p, 0, "1.0", 1, &r);
  CHECK_INT(r.status, PUR_TIMEOUT);

  /* Glob product-prefix discovery (/mg/STAR/share/purser/providers) */
  {
    char mg[256], gp[512], globpat[512];
    const char *gdirs[2];
    snprintf(mg, sizeof mg, "%s/mg", root);
    CHECK(mkdir(mg, 0755) == 0);
    snprintf(gp, sizeof gp, "%s/claude-code", mg);
    CHECK(mkdir(gp, 0755) == 0);
    snprintf(gp, sizeof gp, "%s/claude-code/share", mg);
    CHECK(mkdir(gp, 0755) == 0);
    snprintf(gp, sizeof gp, "%s/claude-code/share/purser", mg);
    CHECK(mkdir(gp, 0755) == 0);
    snprintf(gp, sizeof gp, "%s/claude-code/share/purser/providers", mg);
    CHECK(mkdir(gp, 0755) == 0);
    snprintf(p, sizeof p, "%s/claude", gp);
    write_script(p, "#!/bin/sh\necho '{\"version\":1,\"status\":\"ok\"}'\n", 1);

    snprintf(gp, sizeof gp, "%s/codex-cli", mg);
    CHECK(mkdir(gp, 0755) == 0);
    snprintf(gp, sizeof gp, "%s/codex-cli/share", mg);
    CHECK(mkdir(gp, 0755) == 0);
    snprintf(gp, sizeof gp, "%s/codex-cli/share/purser", mg);
    CHECK(mkdir(gp, 0755) == 0);
    snprintf(gp, sizeof gp, "%s/codex-cli/share/purser/providers", mg);
    CHECK(mkdir(gp, 0755) == 0);
    snprintf(p, sizeof p, "%s/codex", gp);
    write_script(p, "#!/bin/sh\necho '{\"version\":1,\"status\":\"ok\"}'\n", 1);

    snprintf(globpat, sizeof globpat, "%s/*/share/purser/providers", mg);
    gdirs[0] = dir1;
    gdirs[1] = globpat;
    n = pur_discover_providers(gdirs, 2, list, 8);
    CHECK_INT(n, 2);
    CHECK_STR(list[0].id, "claude");
    snprintf(p, sizeof p, "%s/claude", dir1);
    CHECK_STR(list[0].path, p);
    CHECK_STR(list[1].id, "codex");
    snprintf(p, sizeof p, "%s/codex-cli/share/purser/providers/codex", mg);
    CHECK_STR(list[1].path, p);
  }

  /* Cleanup temp files */
  snprintf(p, sizeof p, "rm -rf '%s'", root);
  CHECK(system(p) == 0);
}
