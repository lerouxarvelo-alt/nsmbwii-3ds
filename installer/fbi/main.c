#include <3ds.h>
#include <errno.h>
#include "ui.h"

static bool quitting;
static u64 last_draw;
static Status previous;

static void show(const Screen *s) {
    /* Upper and lower screens are both double-buffered. */
    draw_sky(gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL),400,240);
    draw_menu(gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL),s);
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
    previous=s->status;
    last_draw=osGetTime();
}

static bool progress(const Screen *s) {
    if (!aptMainLoop()) { quitting=true; return false; }
    hidScanInput();
    if (hidKeysDown() & KEY_B) {
        /* Keep the current streams, digest and byte position while paused.
         * Exiting still unwinds the transfer to clean up its own temp file. */
        Screen paused = *s;
        paused.status = PAUSED;
        show(&paused);
        while (aptMainLoop()) {
            hidScanInput();
            u32 keys = hidKeysDown();
            if (keys & (KEY_B | KEY_START)) break;
            if (keys & KEY_A) { show(s); return true; }
            gspWaitForVBlank();
        }
        quitting = true;
        return false;
    }
    if (previous!=s->status || osGetTime()-last_draw>=90) show(s);
    return true;
}

int main(void) {
    gfxInitDefault();
    Screen s={.status=INTRO};
    Result rom=romfsInit();
    if (R_FAILED(rom)) s.status=PACK_ERROR;
    show(&s);
    while(!quitting && aptMainLoop()) {
        hidScanInput();
        u32 keys=hidKeysDown();
        if (keys & (KEY_B | KEY_START)) break;
        if ((keys & KEY_A) && (s.status==INTRO || s.status==CANCELLED)) {
            FS_ArchiveResource sd;
            if (R_FAILED(FSUSER_GetSdmcArchiveResource(&sd)) || !sd.clusterSize) {
                s.status=SD_ERROR;
                s.error=EIO;
            } else {
                s.free_bytes=(u64)sd.clusterSize * sd.freeClusters;
                prepare_files(&s,progress);
            }
            if(!quitting) show(&s);
        }
        if(!quitting) gspWaitForVBlank();
    }
    if(R_SUCCEEDED(rom)) romfsExit();
    gfxExit();
    return 0;
}
