/* Run this native program on the build host to draw the HOME icon and banner.
 * The pictures share the same art as the upper 3DS screen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"

static uint8_t canvas[400*240*3];
static void rgb(const char *name, int w, int h) {
    FILE *f = fopen(name, "wb");
    if (!f) exit(1);
    for(int y=0; y<h; ++y)
        for(int x=0;x<w;++x) {
            const uint8_t *bgr = canvas+3*(x*h+h-y-1);
            putc(bgr[2],f); putc(bgr[1],f); putc(bgr[0],f);
        }
    if (ferror(f) || fclose(f)) exit(1);
}
int main(int argc, char **argv) {
    draw_sky(canvas,48,48);
    rgb("icon.rgb",48,48);
    draw_sky(canvas,256,128);
    rgb("banner.rgb",256,128);
    if (argc==2 && strcmp(argv[1],"--preview")==0) {
        draw_sky(canvas,400,240);
        rgb("top.rgb",400,240);
        for (int n=INTRO; n<=HASH_ERROR; ++n) {
            Screen s={.status=(Status)n,.done=n==COPYING?36:71,.work=100,.file="World1-0.1.2.bpm",
                      .number=1,.total=2,.free_bytes=500*MIB,.required=512*MIB,.error=5};
            draw_menu(canvas,&s);
            char name[32];
            snprintf(name,sizeof name,"panel-%02d.rgb",n);
            rgb(name,320,240);
        }
    }
    return 0;
}
