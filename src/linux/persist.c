#define _GNU_SOURCE
#include "persist.h"
#include "exec.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#include <sys/stat.h>

int rufux_create_persist(const char *dir, const char *label, unsigned long size_mb,
                         int dry_run, char *err, unsigned long cap) {
  if (!label || !label[0]) label = "casper-rw";
  if (size_mb == 0 || size_mb > 16384) { snprintf(err, cap, "size must be 1..16384 MB"); return -1; }
  struct stat st;
  if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) { snprintf(err, cap, "dir '%s' missing", dir); return -1; }
  char path[1024];
  snprintf(path, sizeof path, "%s/%s", dir, label);
  char sz[64];
  snprintf(sz, sizeof sz, "%luM", size_mb);
  // truncate + mkfs.ext4 -L label
  if (dry_run) {
    fprintf(stderr, "+ truncate -s %s %s && mkfs.ext4 -F -L %s %s\n", sz, path, label, path);
    return 0;
  }
  const char *a1[] = {"truncate", "-s", sz, path, NULL};
  char lab[256];
  snprintf(lab, sizeof lab, "%s", label);
  const char *a2[] = {"mkfs.ext4", "-F", "-L", lab, path, NULL};
  // Check prerequisites before creating anything (no stray files).
  if (!rufux_have("truncate")) { snprintf(err, cap, "truncate missing"); return -1; }
  if (!rufux_have("mkfs.ext4")) { snprintf(err, cap, "mkfs.ext4 missing"); return -1; }
  if (rufux_run(a1, 0) != 0) { snprintf(err, cap, "truncate failed"); return -1; }
  if (rufux_run(a2, 0) != 0) { snprintf(err, cap, "mkfs.ext4 persist failed"); return -1; }
  return 0;
}

// Add " persistent" to one boot-menu line. Returns 1 if the line was changed.
static int add_persistent(const char *line, size_t len, FILE *out) {
  const char *end = line + len, *p = line;
  while (p < end && (*p == ' ' || *p == '\t')) p++;
  size_t w = 0;
  while (p + w < end && p[w] != ' ' && p[w] != '\t') w++;
  char copy[4096];
  const char *at = NULL;
  if (len < sizeof copy) {
    memcpy(copy, line, len);
    copy[len] = 0;
    if (strstr(copy, "casper") && !strstr(copy, "persistent")) {
      if (w == 6 && !strncasecmp(p, "append", 6)) {
        at = p + w;  // syslinux: kernel options follow "append"
      } else if ((w == 5 && !strncmp(p, "linux", 5)) || (w == 8 && !strncmp(p, "linuxefi", 8))) {
        const char *k = strstr(copy, "vmlinuz");
        if (k) {  // GRUB: kernel options follow the kernel path
          k += strcspn(k, " \t\r");
          at = line + (k - copy);
        }
      }
    }
  }
  if (!at) { fwrite(line, 1, len, out); return 0; }
  fwrite(line, 1, (size_t)(at - line), out);
  fputs(" persistent", out);
  fwrite(at, 1, (size_t)(end - at), out);
  return 1;
}

int rufux_enable_persistence(const char *dir) {
  static const char *cfg[] = {"boot/grub/grub.cfg", "boot/grub/loopback.cfg",
                              "isolinux/txt.cfg", "isolinux/isolinux.cfg",
                              "syslinux/txt.cfg", "syslinux/syslinux.cfg"};
  int changed = 0;
  for (size_t i = 0; i < sizeof cfg / sizeof *cfg; i++) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, cfg[i]);
    FILE *in = fopen(path, "rb");
    if (!in) continue;
    char *text = NULL;
    size_t textlen = 0;
    FILE *out = open_memstream(&text, &textlen);
    if (!out) { fclose(in); continue; }
    char *line = NULL;
    size_t cap = 0;
    ssize_t n;
    int hits = 0;
    while ((n = getline(&line, &cap, in)) > 0) {
      size_t body = (size_t)n - (line[n-1] == '\n');
      hits += add_persistent(line, body, out);
      if (body != (size_t)n) fputc('\n', out);
    }
    free(line);
    fclose(in);
    fclose(out);
    if (hits) {
      FILE *w = fopen(path, "wb");
      if (w) {
        if (fwrite(text, 1, textlen, w) == textlen) changed += hits;
        fclose(w);
      }
    }
    free(text);
  }
  return changed;
}
