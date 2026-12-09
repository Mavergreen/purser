#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "purser.h"

const char *const PUR_RENEW_STDIN_LINE = "/status\r";

void pur_renew_argv(const char *claude, const char *argv[5]) {
  argv[0] = "/usr/bin/script";
  argv[1] = "-q";
  argv[2] = "/dev/null";
  argv[3] = claude;
  argv[4] = NULL;
}

int pur_find_claude(const char *path_env, int (*is_exec)(const char *path), char *out, size_t n) {
  const char *p = path_env, *end;
  int w;
  if (is_exec("/usr/local/mavergreen/bin/claude")) {
    w = snprintf(out, n, "/usr/local/mavergreen/bin/claude");
    return (w > 0 && (size_t)w < n) ? 0 : -1;
  }
  while (p && *p) {
    size_t len;
    end = strchr(p, ':');
    len = end ? (size_t)(end - p) : strlen(p);
    while (len > 1 && p[len - 1] == '/') len--;
    if (len > 0) {
      w = snprintf(out, n, "%.*s/claude", (int)len, p);
      if (w > 0 && (size_t)w < n && is_exec(out)) return 0;
    }
    p = end ? end + 1 : NULL;
  }
  return -1;
}

static double now_s(void) {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec / 1e6;
}

static int reap(pid_t pid, int *status, int block) {
  for (;;) {
    pid_t r = waitpid(pid, status, block ? 0 : WNOHANG);
    if (r == pid) return 1;
    if (r == 0) return 0;
    if (errno != EINTR) return -1;
  }
}

int pur_run_with_timeout(char *const argv[], const char *cwd, const char *stdin_line, double resend_every_s,
                         int timeout_s) {
  int fds[2], status = 0, devnull, r;
  pid_t pid;
  double start, next_send;
  signal(SIGPIPE, SIG_IGN);
  if (pipe(fds) != 0) return -1;
  pid = fork();
  if (pid < 0) {
    close(fds[0]);
    close(fds[1]);
    return -1;
  }
  if (pid == 0) {
    setpgid(0, 0);
    if (cwd && chdir(cwd) != 0) _exit(127);
    dup2(fds[0], 0);
    devnull = open("/dev/null", O_WRONLY);
    if (devnull >= 0) {
      dup2(devnull, 1);
      dup2(devnull, 2);
    }
    close(fds[0]);
    close(fds[1]);
    execv(argv[0], argv);
    _exit(127);
  }
  setpgid(pid, pid);
  close(fds[0]);
  fcntl(fds[1], F_SETFL, fcntl(fds[1], F_GETFL) | O_NONBLOCK);
  start = now_s();
  next_send = start;
  for (;;) {
    struct timeval tv = {0, 50000};
    r = reap(pid, &status, 0);
    if (r != 0) break;
    if (now_s() - start >= timeout_s) {
      kill(-pid, SIGTERM);
      while (now_s() - start < timeout_s + 1.0) {
        if (reap(pid, &status, 0) != 0) break;
        select(0, NULL, NULL, NULL, &tv);
        tv.tv_sec = 0;
        tv.tv_usec = 50000;
      }
      kill(-pid, SIGKILL);
      reap(pid, &status, 1);
      close(fds[1]);
      return -1;
    }
    if (stdin_line && now_s() >= next_send) {
      ssize_t ignored = write(fds[1], stdin_line, strlen(stdin_line));
      (void)ignored;
      next_send = now_s() + (resend_every_s > 0 ? resend_every_s : 1e9);
    }
    select(0, NULL, NULL, NULL, &tv);
  }
  close(fds[1]);
  if (r < 0) return -1;
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  return -1;
}

pur_renew_next pur_after_renewal(pur_status reread, int64_t before, int64_t after, pur_status *status) {
  if (reread != PUR_OK && reread != PUR_NEEDS_REFRESH) {
    *status = reread;
    return PUR_RENEW_STOP;
  }
  if (after > before) return PUR_RENEW_RETRY;
  *status = PUR_NEEDS_REFRESH;
  return PUR_RENEW_FAILED;
}
