/* Integration test harness only. This file is excluded from the CIA. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "setup.h"
static const char *fault;

/* Inject failures in the host's no-replace operation, after inspection. */
bool host_allow_publish(const char *src, const char *dst) {
    bool installing = strstr(src, ".tmp") && !strcmp(dst, SCRIPTS "World1.gm9");
    if (installing && !strcmp(fault, "publish-error")) {
        errno = EIO;
        return false;
    }
    if ((installing && !strcmp(fault, "publish-conflict")) ||
        (strstr(dst, ".bak") && !strcmp(fault, "backup-conflict"))) {
        FILE *f = fopen(dst, "wx");
        if (!f || fputs("other file", f) < 0 || fclose(f)) _Exit(56);
    }
    return true;
}

static bool redraw(const Screen *s) {
    if (s->status == COPYING && s->number == 2 && s->step > MIB) {
        if (!strcmp(fault, "power-cut")) _Exit(55);
        if (!strcmp(fault, "pause")) return false;
    }
    if (s->status == VERIFYING && s->number == s->total && !s->step) {
        if (!strcmp(fault, "pause-script")) return false;
        if (!strcmp(fault, "change-script")) {
            FILE *f = fopen(SCRIPTS "World1.gm9", "r+b");
            if (!f || fputc('!', f) == EOF || fclose(f)) _Exit(56);
        }
    }
    return true;
}
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    Screen state = {.free_bytes = (uint64_t)strtoul(argv[1], NULL, 10)*MIB};
    fault = argv[2];
    const char *names[] = {"INTRO","CHECKING","COPYING","VERIFYING","READY","CANCELLED",
                           "COLLISION","NO_SPACE","SD_ERROR","PACK_ERROR","HASH_ERROR"};
    Status rc = prepare_files(&state, redraw);
    printf("%s %u\n", names[rc], state.reused);
    return 0;
}
