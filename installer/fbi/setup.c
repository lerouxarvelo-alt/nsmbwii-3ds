/* World 1 setup. Never mount an installed title or write to Luma or a save. */
#include "setup.h"
#include "sha256.h"
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#ifdef __3DS__
#include <3ds.h>
#endif

typedef struct {
    const char *name, *path;
    uint32_t length;
    const char *sha;
} Entry;
#include "payload.h"  /* Generated from checked release inputs, script last. */

/* This exact public script is the only file we may move out of the way. */
static const Entry previous = {
    "World1.gm9", SCRIPTS "World1.gm9", 98051U,
    "2abfacb2bccd2ffa9958ddbb6a397244f76de216b416af97a6b1503e16495852"
};

#define COUNT (sizeof(entries)/sizeof(entries[0]))
static uint8_t buffer[256*1024] __attribute__((aligned(64)));

static int inspect(const char *path, struct stat *st) {
#ifdef __3DS__
    int rc = stat(path, st);
#else
    int rc = lstat(path, st);
#endif
    if (!rc) return 1;
    return errno == ENOENT ? 0 : -1;
}

static bool directory(const char *path) {
    struct stat st;
    int found = inspect(path, &st);
    if (found > 0) return S_ISDIR(st.st_mode);
    return found == 0 && mkdir(path, 0777) == 0;
}

/* newlib's ordinary rename() may delete an existing destination. Publish with
 * a no-replace filesystem operation instead, even after the preflight check. */
static bool publish(const char *src, const char *dst) {
#ifdef __3DS__
    FS_Archive sd;
    Result rc = FSUSER_OpenArchive(&sd, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""));
    if (R_FAILED(rc)) { errno = EIO; return false; }
    rc = FSUSER_RenameFile(sd, fsMakePath(PATH_ASCII, src + 5),
                           sd, fsMakePath(PATH_ASCII, dst + 5));
    FSUSER_CloseArchive(sd);
    if (R_FAILED(rc)) { errno = EIO; return false; }
    return true;
#else
#ifdef W1_TESTING
    extern bool host_allow_publish(const char *, const char *);
    if (!host_allow_publish(src, dst)) return false;
#endif
    if (link(src, dst) != 0) return false;
    return unlink(src) == 0;
#endif
}

static bool verify(const char *path, const Entry *e, Screen *s, Refresh refresh) {
    SHA256 sha;
    sha_begin(&sha);
    int fd = open(path, O_RDONLY);
    if (fd < 0) { s->status = SD_ERROR; return false; }
    s->step = 0;
    for (;;) {
        if (refresh && !refresh(s)) { s->status = CANCELLED; break; }
        ssize_t n = read(fd, buffer, sizeof(buffer));
        if (n < 0) { s->status = SD_ERROR; break; }
        if (!n) {
            if (s->step == e->length && sha_matches(&sha, e->sha)) {
                if (!close(fd)) return true;
                s->status = SD_ERROR;
                return false;
            }
            s->status = s->status == CHECKING ? COLLISION : HASH_ERROR;
            break;
        }
        if ((uint32_t)n > e->length - s->step) { s->status = HASH_ERROR; break; }
        sha_feed(&sha, buffer, (size_t)n);
        s->step += n;
    }
    int error = errno;
    close(fd);
    errno = error;
    return false;
}

/* The replacement has already been closed and verified. Recheck the old
 * script now, after potentially lengthy BPM copies. Do not pause between
 * moving it and installing the new script or attempting a rollback. */
static bool upgrade_script(const char *tmp, Screen *s) {
    char backup[96];
    struct stat st;
    s->status = SD_ERROR;
    for (unsigned n = 0; n < 100; ++n) {
        snprintf(backup, sizeof(backup), PARTS "World1-0.1.0.gm9.bak%02u", n);
        int found = inspect(backup, &st);
        if (found < 0) return false;
        if (found > 0) continue;
        found = inspect(previous.path, &st);
        if (found < 0) return false;
        if (!found || !S_ISREG(st.st_mode) || st.st_size != previous.length) {
            s->status = COLLISION;
            return false;
        }
        s->status = CHECKING;
        s->length = previous.length;
        if (!verify(previous.path, &previous, s, NULL)) return false;
        s->status = SD_ERROR;
        if (!publish(previous.path, backup)) return false;
        if (publish(tmp, previous.path)) return true;
        int error = errno;
        /* Never displace a file that appeared during the swap. On failure
         * the original remains safe at the unique backup path. */
        publish(backup, previous.path);
        errno = error;
        return false;
    }
    errno = EEXIST;
    return false;
}

static bool transfer(const Entry *e, Screen *s, Refresh refresh, bool upgrade) {
    char src[96], tmp[128];
    snprintf(src, sizeof(src), "romfs:/%s", e->name);
    int in = open(src, O_RDONLY);
    if (in < 0) { s->status = PACK_ERROR; return false; }

    /* Never open a preexisting partial file for writing. A power cut may
     * leave one of these behind. Use a fresh name on the next launch. */
    int out = -1;
    for (unsigned n = 0; n < 32; ++n) {
        snprintf(tmp, sizeof(tmp), "%s.tmp%02u", e->path, n);
        struct stat st;
        int found = inspect(tmp, &st);
        if (found < 0) break;
        if (found > 0) continue;
        out = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0666);
        break;
    }
    if (out < 0) { s->status = SD_ERROR; close(in); return false; }

    s->status = COPYING;
    s->step = 0;
    while (true) {
        if (!refresh(s)) { s->status = CANCELLED; break; }
        ssize_t n = read(in, buffer, sizeof(buffer));
        if (n < 0 || (uint32_t)n > e->length - s->step) { s->status = PACK_ERROR; break; }
        if (!n) {
            if (s->step != e->length) s->status = PACK_ERROR;
            else if (fsync(out)) s->status = SD_ERROR;
            else s->status = VERIFYING;
            break;
        }
        if (write(out, buffer, (size_t)n) != n) { s->status = SD_ERROR; break; }
        s->step += n;
    }
    int error = errno;
    if (close(out)) { s->status = SD_ERROR; error = errno; }
    if (close(in)) { s->status = PACK_ERROR; error = errno; }
    if (s->status == VERIFYING) {
        if (verify(tmp, e, s, refresh)) {
            if (upgrade) {
                if (upgrade_script(tmp, s)) return true;
            } else {
                struct stat st;
                if (inspect(e->path, &st) == 0 && publish(tmp, e->path)) return true;
                s->status = SD_ERROR;
            }
        }
        error = errno;
    }
    /* Only the exclusive file created above belongs to this attempt. */
    unlink(tmp);
    errno = error;
    return false;
}

static void select_entry(Screen *s, unsigned i) {
    s->number = i + 1;
    s->file = entries[i].name;
    s->length = entries[i].length;
    s->step = 0;
}

static Status run(Screen *s, Refresh refresh) {
    bool ready[COUNT];
    bool upgrade = false;
    struct stat st;
    s->total = COUNT;
    s->reused = 0;
    s->file = NULL;

    /* Complete preflight before creating any SD entry. The published 512 MiB
     * budget includes the six downloads. Credit only verified copies. */
    s->required = 512U*MIB;
    s->status = CHECKING;
    for (unsigned i=0; i<COUNT; ++i) {
        const Entry *e = &entries[i];
        select_entry(s, i);
        if (!refresh(s)) return CANCELLED;
        int found = inspect(e->path, &st);
        if (found < 0) return SD_ERROR;
        ready[i] = false;
        if (!found) continue;
        if (!S_ISREG(st.st_mode)) return COLLISION;
        if (st.st_size == e->length) {
            if (verify(e->path, e, s, refresh)) {
                ready[i] = true;
                s->required -= e->length;
                ++s->reused;
                continue;
            }
            if (s->status != COLLISION) return s->status;
        }
        if (i != COUNT-1 || strcmp(e->path, previous.path) ||
            st.st_size != previous.length) return COLLISION;
        s->status = CHECKING;
        s->length = previous.length;
        if (!verify(e->path, &previous, s, refresh)) return s->status;
        upgrade = true;
    }
    s->file = NULL;
    if (s->free_bytes < s->required) return NO_SPACE;
    if (s->reused == COUNT) return READY;
    if (!directory("sdmc:/gm9") || !directory("sdmc:/gm9/in") ||
        !directory("sdmc:/gm9/in/World1") || !directory("sdmc:/gm9/scripts"))
        return SD_ERROR;
    /* The menu script is the last file to appear on a fresh card. */
    for (unsigned i=0; i<COUNT; ++i) {
        if (ready[i]) continue;
        select_entry(s, i);
        if (!transfer(&entries[i], s, refresh, upgrade && i == COUNT-1)) return s->status;
    }
    return READY;
}

Status prepare_files(Screen *s, Refresh refresh) {
    s->status = run(s, refresh);
    s->error = s->status == SD_ERROR || s->status == PACK_ERROR ? errno : 0;
    return s->status;
}
