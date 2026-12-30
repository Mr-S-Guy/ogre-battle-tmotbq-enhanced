#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "ui/ui.h"
#include "platform/pad_guide.h"
#include "platform/paths.h"
#include "platform/savestate.h"
#include "game/name_session.h"
#include "platform/platform.h"
#include "platform/pause_menu.h"
#include "res/png.h"
void __real_run_frame(void);
static void compare(void){
    book_labels();
    for(int i=1;i<=125;i++){
        int b=class_base(i),a[8],n=book_targets(i,a);char line[112];
        printf("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", i,b,
        book_word(0x1ef91+2*(i-1)),book_byte(0x1f0ef+i),book_byte(0x1f1d1+i),book_byte(0x1f2b3+i),
        class_ali(i),class_fit(i),book_byte(0x17d34+b),book_byte(0x17d99+b),
        book_word(0x17dff+2*(b-1)),book_word(0x17ec9+2*(b-1)),book_byte(0x17f92+b),
        book_byte(0x1f50c+b)>>4,book_byte(0x1f50c+b)&15,book_byte(0x1f571+b),book_byte(0x1f5d6+b),
        book_byte(0x1f6a0+b),book_byte(0x1f705+b),book_byte(0x1f76a+b),book_byte(0x1f7cf+b),book_byte(0x1f834+b),book_byte(0x1f899+b),book_byte(0x4aed3+i),book_byte(0x4af20+i),book_byte(0x4af6d+i),book_byte(0x4afba+i));
        printf("|");for(int k=0;k<n;k++)printf("%d ",a[k]);
        printf("|%s|%s\n",book_names[i],book_origin(i,line));
    }
}
void __wrap_run_frame(void){compare();__real_run_frame();}
