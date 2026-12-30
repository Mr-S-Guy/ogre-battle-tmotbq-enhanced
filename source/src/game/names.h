// Player nicknames. Original character IDs, name pointers and save bytes
// remain available to the game even while a custom name is displayed.
#pragma once
#include "snes.h"
enum { ARMY_SIZE=100, NICK_MAX=8, NICK_BASE=0x7000, NICK_STRIDE=16 };
typedef struct {
    int id,x,y,tile,header,on_header,up,changed;
    char original[16],name[16];
} NameCard;
int names_inspect(NameCard *c); // visible name. id < 0 means locked
int names_card(NameCard *c);     // editable names only
int names_set(int id, const char *name); // empty restores the native name
// The caller has restored the same screen it suspended at rename_begin.
void names_refresh_card(const NameCard *before);
int names_allowed(int id);
int names_char(int c);
void names_new_game(void);
int names_assign_hook(void);
void names_frame(void);
void names_save_slot(int slot);
void names_load_slot(int slot);
size_t names_state_bytes(const uint8_t *data,size_t n);
void names_state(StateIO *s,int complete);
void names_start(const char *sram_path);
int names_flush(const char *sram_path);
enum { NAMES_FILE_MAX=4096 };
size_t names_pending(uint8_t out[NAMES_FILE_MAX]);
void names_committed(void);
uint32_t names_revision(void);
int names_read_only(void);
int names_try(unsigned off,uint8_t *value);
