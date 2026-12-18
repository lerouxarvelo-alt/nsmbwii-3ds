#pragma once
#include <stdint.h>
#include <stdbool.h>

#define PARTS "sdmc:/gm9/in/World1/"
#define SCRIPTS "sdmc:/gm9/scripts/"
#define MIB (1024U*1024U)

typedef enum {
    INTRO, CHECKING, COPYING, VERIFYING, READY, CANCELLED,
    COLLISION, NO_SPACE, SD_ERROR, PACK_ERROR, HASH_ERROR
} Status;

typedef struct {
    Status status;
    const char *file;
    unsigned number, total, reused;
    uint32_t step, length;
    uint64_t free_bytes, required;
    int error;
} Screen;

/* Called between small reads and writes. Returning false stops before publishing
 * the current file. A subsequent run verifies and reuses earlier files. */
typedef bool (*Refresh)(const Screen *);
Status prepare_files(Screen *s, Refresh refresh);
