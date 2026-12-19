#pragma once
#include <stdint.h>
#include <stdbool.h>

#define PARTS "sdmc:/gm9/in/World1/"
#define SCRIPTS "sdmc:/gm9/scripts/"
#define MIB (1024U*1024U)

typedef enum {
    INTRO, CHECKING, COPYING, VERIFYING, READY, PAUSED, CANCELLED,
    COLLISION, NO_SPACE, SD_ERROR, PACK_ERROR, HASH_ERROR
} Status;

typedef struct {
    Status status;
    const char *file;
    unsigned number, total, reused;
    uint32_t step;
    uint64_t done, work;
    uint64_t free_bytes, required;
    int error;
} Screen;

/* Only a successful publish or full reuse should show 100%. */
static inline unsigned setup_percent(const Screen *s) {
    if (s->status == READY) return 100;
    if (!s->work) return 0;
    return s->done >= s->work ? 99 : (unsigned)(100 * s->done / s->work);
}

/* Called between small reads and writes. Returning false stops before publishing
 * the current file. A subsequent run verifies and reuses earlier files. */
typedef bool (*Refresh)(const Screen *);
Status prepare_files(Screen *s, Refresh refresh);
