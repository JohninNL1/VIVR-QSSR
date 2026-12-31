/* vr_enable.c - mark the game as a PS VR2 app, so Hmd2 lets it drive the headset.
 *
 * sceHmd2Initialize refuses a process whose app info lacks attribute3 bit 0x400 ("PS VR2 supported") with 0x8a72001f.
 * The system reads that attribute from /system_data/priv/mms/appinfo.db when the game launches, so the database is the
 * place to set it (setting it in the running game's kernel record does not stick: VR-DESIGN.md). This payload does it
 * through SQLite itself - a transaction under the database's own locks, indexes and change counter kept - after a
 * consistent backup into /data/vivr/ps5-vi-vr. Run it once with the game closed; again if the log ever says
 * "the game is NOT a PS VR2 app" (a system database refresh can undo it).
 *
 * /data/vivr/ps5-vi-vr/vr-disable present: clears the bit instead (uninstall).
 * Result: /data/vivr/ps5-vi-vr/vr-enable.txt and a notification. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "sqlite3.h"
#include "../vivr_dir.h"

#define DB_PATH "/system_data/priv/mms/appinfo.db"
#define OUT_DIR VIVR_DIR "ps5-vi-vr"
#define LOG_PATH OUT_DIR "/vr-enable.txt"
#define DISABLE_PATH OUT_DIR "/vr-disable"
#include "../vi_titles.h"
#define VR_BIT 0x400

typedef struct notify_request {
    char useless1[45];
    char message[3075];
} notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

static FILE *g_log;

static void say(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    if (g_log) {
        va_start(ap, fmt);
        vfprintf(g_log, fmt, ap);
        va_end(ap);
        fflush(g_log);
    }
}

static void toast(const char *msg) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    snprintf(req.message, sizeof(req.message), "%s", msg);
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

/* every ATTRIBUTE3 row of the game: how many, how many have the bit, the first value */
static int read_attr(sqlite3 *db, const char *title, int *rows, int *with_bit, int64_t *first) {
    sqlite3_stmt *st = NULL;
    *rows = *with_bit = 0;
    *first = 0;
    if (sqlite3_prepare_v2(db, "SELECT val FROM tbl_appinfo WHERE titleId = ?1 AND key = 'ATTRIBUTE3'", -1, &st, NULL) !=
        SQLITE_OK)
        return -1;
    sqlite3_bind_text(st, 1, title, -1, SQLITE_STATIC);
    int rc;
    while ((rc = sqlite3_step(st)) == SQLITE_ROW) {
        const int64_t v = sqlite3_column_int64(st, 0);
        if (*rows == 0)
            *first = v;
        (*rows)++;
        *with_bit += (v & VR_BIT) != 0;
    }
    sqlite3_finalize(st);
    return rc == SQLITE_DONE ? 0 : -1;
}

static int backup(sqlite3 *db, const char *title, char *path, size_t n) {
    const time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    snprintf(path, n, OUT_DIR "/appinfo-%s-%04d%02d%02d-%02d%02d%02d.db", title, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min, tm.tm_sec);
    sqlite3 *dst = NULL;
    if (sqlite3_open(path, &dst) != SQLITE_OK) {
        sqlite3_close(dst);
        return -1;
    }
    sqlite3_backup *b = sqlite3_backup_init(dst, "main", db, "main");
    int rc = b ? sqlite3_backup_step(b, -1) : SQLITE_ERROR;
    if (b)
        sqlite3_backup_finish(b);
    sqlite3_close(dst);
    return rc == SQLITE_DONE ? 0 : -1;
}

/* Registration is per title. Do not mark an unverified version as
 * VR-capable. Clearing a previous registration remains possible. */
static enum vi_build installed_build(const char *title) {
    static const char *const roots[] = {"/user/appmeta", "/system_data/priv/appmeta"};
    for (unsigned i = 0; i < sizeof(roots) / sizeof(roots[0]); ++i) {
        char path[128], text[16384];
        snprintf(path, sizeof(path), "%s/%s/param.json", roots[i], title);
        FILE *f = fopen(path, "r");
        if (!f)
            continue;
        size_t n = fread(text, 1, sizeof(text)-1, f);
        fclose(f);
        text[n] = 0;
        const char *key = strstr(text, "\"contentVersion\"");
        char version[32];
        if (key && sscanf(key, "\"contentVersion\" : \"%31[^\"]\"", version) == 1)
            return vi_version(version);
    }
    return VI_UNKNOWN;
}

static int run(const char *title, int *seen) {
    struct stat st;
    const int disable = stat(DISABLE_PATH, &st) == 0;
    say("vr-enable: %s attribute3 bit 0x%x for %s in %s\n", disable ? "clearing" : "setting", VR_BIT, title,
        DB_PATH);
    sqlite3 *db = NULL;
    if (sqlite3_open_v2(DB_PATH, &db, SQLITE_OPEN_READWRITE, NULL) != SQLITE_OK) {
        say("could not open the database: %s\n", db ? sqlite3_errmsg(db) : "out of memory");
        sqlite3_close(db);
        toast("VR enable: could not open the system app database (see " VIVR_DIR "ps5-vi-vr/vr-enable.txt)");
        return 1;
    }
    sqlite3_busy_timeout(db, 10000); /* the system's own writers hold the lock briefly */
    int rows, with_bit;
    int64_t val;
    if (read_attr(db, title, &rows, &with_bit, &val) != 0) {
        say("could not read the game's attributes: %s\n", sqlite3_errmsg(db));
        sqlite3_close(db);
        toast("VR enable: could not read the app database (see the log)");
        return 1;
    }
    if (!rows) {
        sqlite3_close(db);
        return 0;
    }
    ++*seen;
    const enum vi_build build = installed_build(title);
    say("installed %s version %s\n", title, vi_build_name(build));
    if (!disable && !vi_has_vr_profile(build)) {
        sqlite3_close(db);
        toast(build == VI_003 ? "VR enable: 01.003.001 detected. No VR profile yet. Unchanged."
                              : "VR enable: unknown VI version. Unchanged.");
        return 1;
    }
    say("before: %d row(s), %d with the bit, attribute3 = 0x%llx\n", rows, with_bit, (unsigned long long)val);
    if (disable ? with_bit == 0 : with_bit == rows) {
        say("nothing to do: already %s\n", disable ? "cleared" : "set");
        sqlite3_close(db);
        toast(disable ? "VR enable: the game is already a flat app - nothing changed"
                      : "VR enable: the game is already a PS VR2 app - nothing changed");
        return 0;
    }
    char bak[128];
    if (backup(db, title, bak, sizeof(bak)) != 0) {
        say("could not back the database up to %s: nothing changed\n", bak);
        sqlite3_close(db);
        toast("VR enable: the backup failed - nothing changed (see the log)");
        return 1;
    }
    say("backup: %s\n", bak);
    char *err = NULL;
    /* title is one of the two immutable identifiers below. */
    char sql[192];
    snprintf(sql, sizeof(sql),
             "BEGIN IMMEDIATE; UPDATE tbl_appinfo SET val = val %s WHERE titleId = '%s' AND key = 'ATTRIBUTE3'; COMMIT;",
             disable ? "& ~1024" : "| 1024", title);
    if (sqlite3_exec(db, sql, NULL, NULL, &err) != SQLITE_OK) {
        say("the update failed: %s\n", err ? err : "?");
        sqlite3_free(err);
        sqlite3_exec(db, "ROLLBACK;", NULL, NULL, NULL);
        sqlite3_close(db);
        toast("VR enable: the update failed - nothing changed (see the log)");
        return 1;
    }
    sqlite3_stmt *qc = NULL;
    const char *check = "?";
    if (sqlite3_prepare_v2(db, "PRAGMA quick_check", -1, &qc, NULL) == SQLITE_OK && sqlite3_step(qc) == SQLITE_ROW)
        check = (const char *)sqlite3_column_text(qc, 0);
    say("quick_check: %s\n", check ? check : "?");
    const int healthy = check && strcmp(check, "ok") == 0;
    sqlite3_finalize(qc);
    const int read_ok = read_attr(db, title, &rows, &with_bit, &val) == 0;
    sqlite3_close(db);
    say("after: %d row(s), %d with the bit, attribute3 = 0x%llx\n", rows, with_bit, (unsigned long long)val);
    if (!healthy || !read_ok || !rows || (disable ? with_bit != 0 : with_bit != rows)) {
        toast("VR enable: the database check failed after the change - restore the backup (see the log)");
        return 1;
    }
    toast(disable ? "VR enable: the game is a flat app again. Restart the game."
                  : "VR enable: done - the game is a PS VR2 app. Start (or restart) the game.");
    return 0;
}

int main(void) {
    mkdir(VIVR_DIR_NAME, 0777); /* the folder this build keeps its files in (native/vivr_dir.h) */
    mkdir(OUT_DIR, 0777);
    g_log = fopen(LOG_PATH, "a");
    int seen = 0;
    int rc = run(VI_TITLE_38500, &seen);
    rc |= run(VI_TITLE_01547, &seen);
    if (!seen && !rc) {
        toast("VR enable: no supported VI title installed. Unchanged.");
        rc = 1;
    }
    if (g_log)
        fclose(g_log);
    return rc;
}
