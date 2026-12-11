#define UNICODE
#define _UNICODE
#include "table.h"
#include <string.h>
#include <time.h>

enum { NEW_GAME=100, SHOW_RULES, LAST_TRICK, QUIT_GAME, FAST_PLAY };
enum { BID_DOWN=200, BID_UP, BID_NOW, PASS_NOW, BURY_NOW, TRUMP_CLUBS,
       TRUMP_DIAMONDS, TRUMP_SPADES, TRUMP_HEARTS, CONTINUE_GAME, BUTTON_END };
static Game game;
static View view;
static HWND window, buttons[BUTTON_END-BID_DOWN];
static HFONT button_font;
static int font_height,fast,paused;
static DWORD next_move;
static HINSTANCE app;
static const wchar_t *const captions[]={L"\x2212",L"+",L"Bid",L"Pass",L"Keep this nest",
    L"Clubs",L"Diamonds",L"Spades",L"Hearts",L"Next hand"};

static void action_button(int id,int x,int y,int width,const wchar_t *caption,int enabled) {
    HWND b=buttons[id-BID_DOWN]; wchar_t old[64];
    GetWindowTextW(b,old,64);
    if (lstrcmpW(old,caption)) SetWindowTextW(b,caption);
    SetWindowPos(b,NULL,(int)(view.ox+x*view.scale),(int)(view.oy+y*view.scale),
                 (int)(width*view.scale),(int)(32*view.scale),SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
    EnableWindow(b,enabled);
}
static void controls(void) {
    int id,first=-1,last=-1;
    wchar_t bid[40];
    if (game.phase==ALL_PASS || game.phase==HAND_OVER || game.phase==MATCH_OVER) first=last=CONTINUE_GAME;
    else if (game.turn==SOUTH) {
        if (game.phase==AUCTION) { first=BID_DOWN; last=PASS_NOW; }
        if (game.phase==DISCARD) first=last=BURY_NOW;
        if (game.phase==NAME_TRUMP) { first=TRUMP_CLUBS; last=TRUMP_HEARTS; }
    }
    for (id=BID_DOWN;id<BUTTON_END;++id) if (id<first || id>last) {
        HWND b=buttons[id-BID_DOWN];
        if (GetFocus()==b) SetFocus(window);
        ShowWindow(b,SW_HIDE);
    }
    if (first==BID_DOWN) {
        wsprintfW(bid,L"Bid %d",view.bid_choice);
        action_button(BID_DOWN,352,374,35,captions[0],view.bid_choice>minimum_bid(&game));
        action_button(BID_NOW,390,374,99,bid,1);
        action_button(BID_UP,492,374,35,captions[1],view.bid_choice<120);
        action_button(PASS_NOW,540,374,68,L"Pass",1);
    } else if (first==BURY_NOW) action_button(BURY_NOW,407,340,146,L"Keep this nest",num_selected(view.selected)==5);
    else if (first==TRUMP_CLUBS) {
        for (id=first;id<=last;++id) action_button(id,287+(id-first)*98,339,92,suit_names[id-first],1);
    } else if (first==CONTINUE_GAME) {
        action_button(first,416,374,128,game.phase==MATCH_OVER?L"Play again":
                      game.phase==ALL_PASS?L"Deal again":L"Next hand",1);
    }
}
static void changed(void) {
    DWORD delay=fast?215:645;
    view.bid_choice=minimum_bid(&game);
    view.hover=-1; view.keyboard=0; view.focus_card=0;
    if (game.phase==TRICK_WON) delay=fast?660:1450;
    if (game.phase==DISCARD || game.phase==NAME_TRUMP) delay=fast?380:1050;
    next_move=GetTickCount()+delay;
    EnableMenuItem(GetMenu(window),LAST_TRICK,MF_BYCOMMAND|(game.completed?MF_ENABLED:MF_GRAYED));
    controls(); InvalidateRect(window,NULL,FALSE);
}
static void restart(void) {
    LARGE_INTEGER t; QueryPerformanceCounter(&t);
    start_match(&game,(unsigned)t.LowPart^(unsigned)time(NULL)^GetTickCount());
    view.selected=0; view.moving_card=-1;
    changed();
}
static void animate_move(int seat) {
    view.move_start=GetTickCount();
    view.moving_seat=seat; view.moving_card=game.trick[game.played-1];
}
static void tick(void) {
    Phase before; int seat;
    if (paused || IsIconic(window)) return;
    if (view.moving_card>=0) {
        if (GetTickCount()-view.move_start>=215) view.moving_card=-1;
        InvalidateRect(window,NULL,FALSE);
    }
    if ((LONG)(GetTickCount()-next_move)<0) return;
    if (game.phase==TRICK_WON) { collect(&game); changed(); return; }
    if (game.turn==SOUTH) return;
    before=game.phase; seat=game.turn;
    if (before!=AUCTION && before!=DISCARD && before!=NAME_TRUMP && before!=PLAY) return;
    computer_move(&game);
    if (before==PLAY) animate_move(seat);
    changed();
}
static int choose_card(int i) {
    if (game.turn!=SOUTH || i<0 || i>=game.hands[SOUTH].size) return 0;
    if (game.phase==DISCARD) {
        unsigned mask=1u<<i;
        if (!(view.selected&mask) && num_selected(view.selected)==5) { MessageBeep(MB_OK); return 0; }
        view.selected^=mask;
        controls(); InvalidateRect(window,NULL,FALSE); return 1;
    }
    if (game.phase==PLAY) {
        if (!play(&game,i)) { MessageBeep(MB_OK); return 0; }
        animate_move(SOUTH); changed(); return 1;
    }
    return 0;
}
static void rules(void) {
    MessageBoxW(window,
      L"You and North play against East and West. The higher team score wins once a team reaches 300. A tie needs another hand.\n\n"
      L"Each player gets nine cards. Five go into the nest. Each suit runs from 5 through Ace, with Jack = 11, Queen = 12, King = 13 and Ace = 14.\n\n"
      L"Bidding starts to the dealer's left at 70. Raise in steps of 5 or pass for the hand. Four passes cause a new deal. The high bidder takes the nest, puts any five cards back, then names trump.\n\n"
      L"The player to the dealer's left leads. Follow the led suit if you can. The highest trump wins, otherwise the highest card of the led suit wins. The winner leads next.\n\n"
      L"The Joker is the Rook Bird and beats every card. You may play it at any time. Leading it calls for trump. If trump is led and the Joker is your only trump, you must play it.\n\n"
      L"Fives score 5 each. Tens and Aces score 10 each. The Joker scores 20. The last trick also wins the nest. A team that misses its bid loses the bid amount. Otherwise, each team scores its captured points.\n\n"
      L"Click a card to play or select it. Use Left / Right and Enter for cards, or Tab and Space for buttons. F3 shows the last trick.",
      L"How to play Rook",MB_OK|MB_ICONINFORMATION);
}
static void card_name(int c,wchar_t *out) {
    static const wchar_t *const ranks[]={L"5",L"6",L"7",L"8",L"9",L"10",L"Jack",L"Queen",L"King",L"Ace"};
    if (c==JOKER) lstrcpyW(out,L"Joker (Rook Bird)");
    else wsprintfW(out,L"%s of %s",ranks[c%10],suit_names[c/10]);
}
static void last_trick(void) {
    wchar_t msg[420],line[85],name[44]; int i;
    if (!game.completed) return;
    wsprintfW(msg,L"Trick %d\n\n",game.completed);
    for (i=0;i<4;++i) {
        int seat=(game.previous_leader+i)%4;
        card_name(game.previous[i],name);
        wsprintfW(line,L"%s    %s%s\n",seat_names[seat],name,seat==game.previous_winner?L"   (winner)":L"");
        lstrcatW(msg,line);
    }
    MessageBoxW(window,msg,L"Last trick",MB_OK);
}
static void command(int id) {
    if (id==SHOW_RULES || id==LAST_TRICK || id==NEW_GAME) {
        paused=1;
        if (id==SHOW_RULES) rules();
        if (id==LAST_TRICK) last_trick();
        if (id==NEW_GAME && MessageBoxW(window,L"End this match and deal a new game?",L"New game",
                            MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES) restart();
        paused=0; next_move=GetTickCount()+650; return;
    }
    if (id==QUIT_GAME) { SendMessageW(window,WM_CLOSE,0,0); return; }
    if (id==FAST_PLAY) {
        fast=!fast;
        CheckMenuItem(GetMenu(window),FAST_PLAY,MF_BYCOMMAND|(fast?MF_CHECKED:MF_UNCHECKED)); return;
    }
    if (id< BID_DOWN || id>=BUTTON_END) return;
    if (id==CONTINUE_GAME) {
        if (game.phase==MATCH_OVER) restart();
        else if (game.phase==HAND_OVER || game.phase==ALL_PASS) { next_deal(&game); view.selected=0; changed(); }
        return;
    }
    if (game.turn!=SOUTH) return;
    if (game.phase==AUCTION) {
        if (id==BID_NOW || id==PASS_NOW) { offer(&game,id==BID_NOW?view.bid_choice:0); changed(); }
        else {
            if (id==BID_DOWN && view.bid_choice>minimum_bid(&game)) view.bid_choice-=5;
            if (id==BID_UP && view.bid_choice<120) view.bid_choice+=5;
            controls();
        }
    }
    if (game.phase==DISCARD && id==BURY_NOW && bury(&game,view.selected)) {
        view.selected=0; changed();
    }
    if (game.phase==NAME_TRUMP && id>=TRUMP_CLUBS && id<=TRUMP_HEARTS) {
        name_trump(&game,id-TRUMP_CLUBS); changed();
    }
}
static void resized(int w,int h) {
    int i,sz; HFONT old;
    if (w<1 || h<1) return;
    layout(&view,w,h); sz=(int)(15*view.scale+.5f);
    if (sz!=font_height) {
        old=button_font; font_height=sz;
        button_font=CreateFontW(-sz,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
                    CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        for (i=0;i<BUTTON_END-BID_DOWN;++i) SendMessageW(buttons[i],WM_SETFONT,(WPARAM)button_font,TRUE);
        if (old) DeleteObject(old);
    }
    controls(); InvalidateRect(window,NULL,FALSE);
}
static HMENU make_menu(void) {
    HMENU bar=CreateMenu(),games=CreatePopupMenu(),help=CreatePopupMenu();
    AppendMenuW(games,MF_STRING,NEW_GAME,L"&New game\tF2");
    AppendMenuW(games,MF_STRING,LAST_TRICK,L"Show last &trick\tF3");
    AppendMenuW(games,MF_STRING,FAST_PLAY,L"&Fast play");
    AppendMenuW(games,MF_SEPARATOR,0,NULL);
    AppendMenuW(games,MF_STRING,QUIT_GAME,L"E&xit");
    AppendMenuW(help,MF_STRING,SHOW_RULES,L"&How to play\tF1");
    AppendMenuW(bar,MF_POPUP,(UINT_PTR)games,L"&Game");
    AppendMenuW(bar,MF_POPUP,(UINT_PTR)help,L"&Help"); return bar;
}
static LRESULT CALLBACK wnd_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        int i; window=hwnd;
        for (i=0;i<BUTTON_END-BID_DOWN;++i) {
            buttons[i]=CreateWindowExW(0,L"BUTTON",captions[i],WS_CHILD|WS_TABSTOP|BS_PUSHBUTTON,
                        0,0,1,1,hwnd,(HMENU)(INT_PTR)(BID_DOWN+i),app,NULL);
        }
        restart(); SetTimer(hwnd,1,30,NULL); return 0;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO *m=(MINMAXINFO*)lp;
        m->ptMinTrackSize.x=700; m->ptMinTrackSize.y=505; return 0;
    }
    case WM_SIZE: resized(LOWORD(lp),HIWORD(lp)); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps),buffer=CreateCompatibleDC(dc);
        HBITMAP bitmap=CreateCompatibleBitmap(dc,view.width,view.height);
        HGDIOBJ old=SelectObject(buffer,bitmap);
        paint_table(buffer,&game,&view); BitBlt(dc,0,0,view.width,view.height,buffer,0,0,SRCCOPY);
        SelectObject(buffer,old); DeleteObject(bitmap); DeleteDC(buffer); EndPaint(hwnd,&ps); return 0;
    }
    case WM_TIMER: tick(); return 0;
    case WM_ENTERMENULOOP: paused=1; return 0;
    case WM_EXITMENULOOP: paused=0; return 0;
    case WM_COMMAND: command(LOWORD(wp)); return 0;
    case WM_LBUTTONDOWN: {
        int i=hit_card(&game,&view,(short)LOWORD(lp),(short)HIWORD(lp));
        SetFocus(hwnd); view.keyboard=0; choose_card(i); return 0;
    }
    case WM_MOUSEMOVE: {
        int i=hit_card(&game,&view,(short)LOWORD(lp),(short)HIWORD(lp));
        int valid=game.turn==SOUTH && (game.phase==DISCARD || (game.phase==PLAY && legal(&game,i)));
        if (!valid) i=-1;
        if (i!=view.hover || view.keyboard) {
            TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,hwnd,0};
            view.hover=i; view.keyboard=0; TrackMouseEvent(&track); InvalidateRect(hwnd,NULL,FALSE);
        }
        if (i>=0) SetCursor(LoadCursorW(NULL,IDC_HAND));
        return 0;
    }
    case WM_MOUSELEAVE: view.hover=-1; InvalidateRect(hwnd,NULL,FALSE); return 0;
    case WM_KEYDOWN:
        if (game.turn==SOUTH && (game.phase==PLAY || game.phase==DISCARD)) {
            int n=game.hands[SOUTH].size;
            if (wp==VK_LEFT || wp==VK_RIGHT) {
                int i; int direction=wp==VK_LEFT?-1:1;
                if (!view.keyboard) view.focus_card=direction>0?n-1:0;
                for (i=0;i<n;++i) {
                    view.focus_card=(view.focus_card+n+direction)%n;
                    if (game.phase==DISCARD || legal(&game,view.focus_card)) break;
                }
                view.hover=-1; view.keyboard=1; InvalidateRect(hwnd,NULL,FALSE); return 0;
            }
            if (view.keyboard && (wp==VK_RETURN || wp==VK_SPACE)) { choose_card(view.focus_card); return 0; }
        }
        break;
    case WM_DESTROY: KillTimer(hwnd,1); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
int WINAPI WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR args,int show) {
    WNDCLASSW wc; RECT area={0},rect={0,0,960,600}; MSG msg; int w,h;
    (void)prev; (void)args; app=inst;
    if (!table_start(inst)) {
        MessageBoxW(NULL,L"Windows could not load the card artwork.",L"Rook",MB_OK|MB_ICONERROR);
        table_stop(); return 1;
    }
    memset(&wc,0,sizeof(wc)); wc.hInstance=inst; wc.lpfnWndProc=wnd_proc;
    wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1)); wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    wc.lpszClassName=L"RookPartnershipTable";
    if (!RegisterClassW(&wc)) { table_stop(); return 1; }
    SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,TRUE);
    w=rect.right-rect.left; h=rect.bottom-rect.top;
    if (w>area.right-area.left) w=area.right-area.left;
    if (h>area.bottom-area.top) h=area.bottom-area.top;
    window=CreateWindowExW(WS_EX_CONTROLPARENT,wc.lpszClassName,L"Rook",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
            area.left+(area.right-area.left-w)/2,area.top+(area.bottom-area.top-h)/2,w,h,NULL,make_menu(),inst,NULL);
    if (!window) { table_stop(); return 1; }
    ShowWindow(window,show); UpdateWindow(window);
    while (GetMessageW(&msg,NULL,0,0)>0) {
        if (msg.message==WM_KEYDOWN && msg.wParam>=VK_F1 && msg.wParam<=VK_F3) {
            command(msg.wParam==VK_F1?SHOW_RULES:msg.wParam==VK_F2?NEW_GAME:LAST_TRICK); continue;
        }
        if (msg.message==WM_KEYDOWN && msg.wParam==VK_TAB) {
            HWND focus=GetFocus(),next=GetNextDlgTabItem(window,focus==window?NULL:focus,
                                                        GetKeyState(VK_SHIFT)<0);
            if (next && IsWindowVisible(next) && IsWindowEnabled(next)) SetFocus(next);
            continue;
        }
        if (msg.message==WM_KEYDOWN && GetFocus()!=window && IsChild(window,GetFocus())) {
            if (msg.wParam==VK_RETURN) { SendMessageW(GetFocus(),BM_CLICK,0,0); continue; }
            if (msg.wParam==VK_LEFT || msg.wParam==VK_RIGHT) {
                if (game.phase==DISCARD || game.phase==PLAY) {
                    SetFocus(window); SendMessageW(window,WM_KEYDOWN,msg.wParam,0); continue;
                }
            }
        }
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    if (button_font) DeleteObject(button_font);
    table_stop(); return (int)msg.wParam;
}
