#ifndef RUFUX_PERSIST_H
#define RUFUX_PERSIST_H
// casper-rw / persistence file creation.
int rufux_create_persist(const char *dir, const char *label, unsigned long size_mb,
                         int dry_run, char *err, unsigned long cap);
// Add the "persistent" boot option to the casper boot menus under dir.
// Returns the number of boot entries changed.
int rufux_enable_persistence(const char *dir);
#endif
