#ifndef ROOK_TABLE_H
#define ROOK_TABLE_H
#include <windows.h>
#include "game.h"

typedef struct {
    int width, height, hover, focus_card, keyboard, bid_choice;
    unsigned selected;
    float scale, ox, oy;
    DWORD move_start;
    int moving_card, moving_seat;
} View;
extern const wchar_t *const seat_names[4];
extern const wchar_t *const suit_names[4];
int table_start(HINSTANCE instance);
void table_stop(void);
void layout(View *v, int w, int h);
void paint_table(HDC dc, const Game *g, const View *v);
int hit_card(const Game *g, const View *v, int x, int y);
int num_selected(unsigned mask);
#endif
