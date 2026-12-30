// Rename borrows the native opening screen in a temporary machine state.
#pragma once
int name_screen(void);
void name_type(const char *s);
void name_input_reset(void);
int rename_active(void);
int rename_begin(int id);
int rename_done(void);
void rename_cancel(void);
void rename_original(void);
int rename_return(void);  // 1 accepted, 0 cancelled
