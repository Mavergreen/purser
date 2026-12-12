#define _DEFAULT_SOURCE
#define _DARWIN_C_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "purser.h"

extern char **environ;

#define PUR_MAX_OUTPUT 65536
#define PUR_MAVERGREEN_BIN "/usr/local/mavergreen/bin"

static int cmp_discovered(const void *a, const void *b) {
  const pur_discovered *da = (const pur_discovered *)a;
  const pur_discovered *db = (const pur_discovered *)b;
  return strcmp(da->id, db->id);
}

static int already_seen(const pur_discovered *list, int count, const char *id) {
  int i;
  for (i = 0; i < count; i++) {
    if (strcmp(list[i].id, id) == 0) return 1;
  }
  return 0;
}

static int cmp_str(const void *a, const void *b) {
  const char *sa = *(const char *const *)a;
  const char *sb = *(const char *const *)b;
  return strcmp(sa, sb);
}

static void scan_one_dir(const char *dir, pur_discovered *out, int *count, int max) {
  DIR *dp;
  struct dirent *ent;
  if (!dir || !dir[0] || *count >= max) return;
  dp = opendir(dir);
  if (!dp) return;
  while ((ent = readdir(dp)) != NULL && *count < max) {
    char full[1024];
    struct stat st;
    int w;
    if (ent->d_name[0] == '.') continue;
    if (strlen(ent->d_name) >= sizeof out[0].id) continue;
    if (already_seen(out, *count, ent->d_name)) continue;
    w = snprintf(full, sizeof full, "%s/%s", dir, ent->d_name);
    if (w <= 0 || (size_t)w >= sizeof full) continue;
    if (stat(full, &st) != 0 || !S_ISREG(st.st_mode)) continue;
    if (access(full, X_OK) != 0) continue;
    snprintf(out[*count].id, sizeof out[*count].id, "%s", ent->d_name);
    snprintf(out[*count].path, sizeof out[*count].path, "%s", full);
    (*count)++;
  }
  closedir(dp);
}

static void scan_glob_dir(const char *prefix, const char *suffix, pur_discovered *out, int *count, int max) {
  DIR *dp;
  struct dirent *ent;
  char **names = NULL;
  size_t n = 0, cap = 0, i;
  dp = opendir(prefix);
  if (!dp) return;
  while ((ent = readdir(dp)) != NULL) {
    char *copy;
    if (ent->d_name[0] == '.') continue;
    if (n == cap) {
      size_t ncap = cap ? cap * 2 : 16;
      char **nn = realloc(names, ncap * sizeof(char *));
      if (!nn) break;
      names = nn;
      cap = ncap;
    }
    copy = malloc(strlen(ent->d_name) + 1);
    if (!copy) break;
    strcpy(copy, ent->d_name);
    names[n++] = copy;
  }
  closedir(dp);
  if (n > 1) qsort(names, n, sizeof(char *), cmp_str);
  for (i = 0; i < n && *count < max; i++) {
    char sub[1024];
    int w = snprintf(sub, sizeof sub, "%s/%s/%s", prefix, names[i], suffix);
    if (w > 0 && (size_t)w < sizeof sub) scan_one_dir(sub, out, count, max);
  }
  for (i = 0; i < n; i++) free(names[i]);
  free(names);
}

int pur_discover_providers(const char *const *dirs, int ndirs, pur_discovered *out, int max) {
  int count = 0, d;
  if (!dirs || ndirs <= 0 || !out || max <= 0) return 0;
  for (d = 0; d < ndirs && count < max; d++) {
    const char *wild;
    if (!dirs[d] || !dirs[d][0]) continue;
    wild = strstr(dirs[d], "/*/");
    if (wild) {
      char prefix[1024];
      size_t plen = (size_t)(wild - dirs[d]);
      if (plen > 0 && plen < sizeof prefix) {
        memcpy(prefix, dirs[d], plen);
        prefix[plen] = '\0';
        scan_glob_dir(prefix, wild + 3, out, &count, max);
      }
    } else {
      scan_one_dir(dirs[d], out, &count, max);
    }
  }
  if (count > 1) qsort(out, (size_t)count, sizeof out[0], cmp_discovered);
  return count;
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

static int path_contains(const char *path, const char *segment) {
  size_t seglen = strlen(segment);
  const char *p = path;
  while (p && *p) {
    const char *end = strchr(p, ':');
    size_t len = end ? (size_t)(end - p) : strlen(p);
    while (len > 1 && p[len - 1] == '/') len--;
    if (len == seglen && memcmp(p, segment, seglen) == 0) return 1;
    p = end ? end + 1 : NULL;
  }
  return 0;
}

static int is_overridden_env(const char *entry) {
  return strncmp(entry, "PURSER_PROTOCOL=", 16) == 0 ||
         strncmp(entry, "PURSER_INTERACTIVE=", 19) == 0 ||
         strncmp(entry, "PURSER_VERSION=", 15) == 0 ||
         strncmp(entry, "PATH=", 5) == 0;
}

static char *dup_fmt(const char *k, const char *v) {
  size_t len = strlen(k) + 1 + strlen(v) + 1;
  char *s = malloc(len);
  if (!s) return NULL;
  snprintf(s, len, "%s=%s", k, v);
  return s;
}

static char **build_child_env(int interactive, const char *app_version, char **owned, int *nowned) {
  const char *orig_path = getenv("PATH");
  size_t n = 0, i = 0;
  char **envp;
  char *path_val, *proto_val, *inter_val, *ver_val;
  *nowned = 0;
  if (environ) {
    while (environ[n]) n++;
  }
  envp = calloc(n + 5, sizeof(char *));
  if (!envp) return NULL;
  if (environ) {
    size_t j;
    for (j = 0; j < n; j++) {
      if (!is_overridden_env(environ[j])) envp[i++] = environ[j];
    }
  }
  if (!orig_path || !*orig_path) {
    path_val = dup_fmt("PATH", PUR_MAVERGREEN_BIN ":/usr/bin:/bin");
  } else if (path_contains(orig_path, PUR_MAVERGREEN_BIN)) {
    path_val = dup_fmt("PATH", orig_path);
  } else {
    size_t plen = strlen("PATH=") + strlen(PUR_MAVERGREEN_BIN) + 1 + strlen(orig_path) + 1;
    path_val = malloc(plen);
    if (path_val) snprintf(path_val, plen, "PATH=%s:%s", PUR_MAVERGREEN_BIN, orig_path);
  }
  proto_val = dup_fmt("PURSER_PROTOCOL", "1");
  inter_val = dup_fmt("PURSER_INTERACTIVE", interactive ? "1" : "0");
  ver_val = dup_fmt("PURSER_VERSION", app_version ? app_version : "0");
  if (!path_val || !proto_val || !inter_val || !ver_val) {
    free(path_val);
    free(proto_val);
    free(inter_val);
    free(ver_val);
    free(envp);
    return NULL;
  }
  owned[(*nowned)++] = path_val;
  owned[(*nowned)++] = proto_val;
  owned[(*nowned)++] = inter_val;
  owned[(*nowned)++] = ver_val;
  envp[i++] = path_val;
  envp[i++] = proto_val;
  envp[i++] = inter_val;
  envp[i++] = ver_val;
  envp[i] = NULL;
  return envp;
}

static void free_child_env(char **envp, char **owned, int nowned) {
  int i;
  for (i = 0; i < nowned; i++) free(owned[i]);
  free(envp);
}

static void drain_pipe(int fd, char *buf, size_t *len, int *overflow, int *eof) {
  char tmp[4096];
  for (;;) {
    ssize_t n = read(fd, tmp, sizeof tmp);
    if (n > 0) {
      if (!*overflow && *len + (size_t)n <= PUR_MAX_OUTPUT) {
        memcpy(buf + *len, tmp, (size_t)n);
        *len += (size_t)n;
      } else {
        *overflow = 1;
      }
    } else if (n == 0) {
      *eof = 1;
      return;
    } else if (errno == EINTR) {
      continue;
    } else {
      return;
    }
  }
}

void pur_run_provider(const char *path, int interactive, const char *app_version, int timeout_s,
                      pur_provider_result *out) {
  int fds[2], status = 0, devnull, r;
  int eof = 0, exited = 0, overflow = 0, timed_out = 0;
  pid_t pid;
  double start;
  char *buf;
  size_t len = 0;
  char *argv[2];
  char *owned[4];
  int nowned = 0;
  char **envp;

  memset(out, 0, sizeof *out);
  out->status = PUR_UNEXPECTED;
  if (!path || !*path || timeout_s <= 0) return;

  buf = malloc(PUR_MAX_OUTPUT + 1);
  if (!buf) return;
  envp = build_child_env(interactive, app_version, owned, &nowned);
  if (!envp) {
    free(buf);
    return;
  }

  signal(SIGPIPE, SIG_IGN);
  if (pipe(fds) != 0) {
    free_child_env(envp, owned, nowned);
    free(buf);
    return;
  }

  argv[0] = (char *)path;
  argv[1] = NULL;

  pid = fork();
  if (pid < 0) {
    close(fds[0]);
    close(fds[1]);
    free_child_env(envp, owned, nowned);
    free(buf);
    return;
  }
  if (pid == 0) {
    setpgid(0, 0);
    devnull = open("/dev/null", O_RDWR);
    if (devnull >= 0) {
      dup2(devnull, 0);
      dup2(devnull, 2);
      if (devnull > 2) close(devnull);
    }
    dup2(fds[1], 1);
    close(fds[0]);
    close(fds[1]);
    execve(path, argv, envp);
    _exit(127);
  }

  setpgid(pid, pid);
  close(fds[1]);
  free_child_env(envp, owned, nowned);
  fcntl(fds[0], F_SETFL, fcntl(fds[0], F_GETFL) | O_NONBLOCK);
  start = now_s();

  while (!eof || !exited) {
    fd_set rfds;
    struct timeval tv = {0, 50000};
    if (now_s() - start >= timeout_s) {
      timed_out = 1;
      kill(-pid, SIGTERM);
      while (!exited && now_s() - start < timeout_s + 1.0) {
        if (reap(pid, &status, 0) != 0) {
          exited = 1;
          break;
        }
        tv.tv_sec = 0;
        tv.tv_usec = 50000;
        select(0, NULL, NULL, NULL, &tv);
      }
      if (!exited) {
        kill(-pid, SIGKILL);
        reap(pid, &status, 1);
        exited = 1;
      }
      break;
    }
    if (!eof) {
      FD_ZERO(&rfds);
      FD_SET(fds[0], &rfds);
      r = select(fds[0] + 1, &rfds, NULL, NULL, &tv);
      if (r > 0 && FD_ISSET(fds[0], &rfds)) drain_pipe(fds[0], buf, &len, &overflow, &eof);
    } else {
      select(0, NULL, NULL, NULL, &tv);
    }
    if (!exited) {
      r = reap(pid, &status, 0);
      if (r != 0) {
        exited = 1;
        if (!eof) drain_pipe(fds[0], buf, &len, &overflow, &eof);
      }
    }
  }
  close(fds[0]);

  if (timed_out) {
    free(buf);
    out->status = PUR_TIMEOUT;
    return;
  }
  if (overflow) {
    free(buf);
    out->status = PUR_UNEXPECTED;
    return;
  }

  buf[len] = '\0';
  pur_parse_provider_output(buf, len, out);
  free(buf);

  if (out->status == PUR_ERROR) return;
  if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
    memset(&out->usage, 0, sizeof out->usage);
    out->message[0] = '\0';
    out->status = PUR_UNEXPECTED;
  }
}
