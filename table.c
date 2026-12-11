#include "table.h"
#include <ole2.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The flat GDI+ API keeps the rendering code and the executable entirely C. */
typedef struct { float x,y; } FPoint;
typedef struct { unsigned version; void *debug; BOOL background, codecs; } GdiOptions;
extern int WINAPI GdiplusStartup(ULONG_PTR*,const GdiOptions*,void*);
extern void WINAPI GdiplusShutdown(ULONG_PTR);
extern int WINAPI GdipLoadImageFromStream(void*,void**);
extern int WINAPI GdipDisposeImage(void*);
extern int WINAPI GdipCreateFromHDC(HDC,void**);
extern int WINAPI GdipDeleteGraphics(void*);
extern int WINAPI GdipSetInterpolationMode(void*,int);
extern int WINAPI GdipSetPixelOffsetMode(void*,int);
extern int WINAPI GdipCreateImageAttributes(void**);
extern int WINAPI GdipDisposeImageAttributes(void*);
extern int WINAPI GdipSetImageAttributesColorMatrix(void*,int,BOOL,const float*,const float*,int);
extern int WINAPI GdipDrawImagePointsRect(void*,void*,const FPoint*,int,float,float,float,float,int,void*,void*,void*);
static ULONG_PTR token;
static IStream *stream;
static void *deck_image;
static void *muted_ink;
static HBITMAP cloth;
static int cloth_w,cloth_h;

const wchar_t *const seat_names[]={L"South",L"West",L"North",L"East"};
const wchar_t *const suit_names[]={L"Clubs",L"Diamonds",L"Spades",L"Hearts"};
static const COLORREF white=RGB(254,253,240), soft=RGB(209,229,212), gold=RGB(255,227,157);
int num_selected(unsigned mask) {
    int n=0;
    while (mask) { n+=mask&1; mask>>=1; }
    return n;
}
int table_start(HINSTANCE instance) {
    GdiOptions opts={1,0,0,0};
    static const float muted[25]={
        .62f,0,0,0,0, 0,.69f,0,0,0, 0,0,.63f,0,0,
        0,0,0,1,0, .04f,.07f,.05f,0,1
    };
    HRSRC res=FindResourceW(instance,MAKEINTRESOURCEW(101),MAKEINTRESOURCEW(10));
    HGLOBAL mem, source;
    void *dst;
    DWORD bytes;
    if (!res || GdiplusStartup(&token,&opts,NULL)) return 0;
    bytes=SizeofResource(instance,res); source=LoadResource(instance,res);
    mem=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if (!source || !mem) return 0;
    dst=GlobalLock(mem);
    if (!dst) { GlobalFree(mem); return 0; }
    memcpy(dst,LockResource(source),bytes);
    GlobalUnlock(mem);
    if (CreateStreamOnHGlobal(mem,TRUE,&stream)<0) { GlobalFree(mem); return 0; }
    if (GdipLoadImageFromStream(stream,&deck_image)) return 0;
    if (!GdipCreateImageAttributes(&muted_ink))
        GdipSetImageAttributesColorMatrix(muted_ink,1,TRUE,muted,NULL,0);
    return 1;
}
void table_stop(void) {
    if (cloth) DeleteObject(cloth);
    if (muted_ink) GdipDisposeImageAttributes(muted_ink);
    if (deck_image) GdipDisposeImage(deck_image);
    if (stream) stream->lpVtbl->Release(stream);
    if (token) GdiplusShutdown(token);
}
void layout(View *v,int w,int h) {
    float sx=w/960.0f,sy=h/600.0f;
    v->width=w; v->height=h; v->scale=sx<sy?sx:sy;
    v->ox=(w-960*v->scale)/2; v->oy=(h-600*v->scale)/2;
}
static int px(const View *v,float x) { return (int)(v->ox+x*v->scale+0.5f); }
static int py(const View *v,float y) { return (int)(v->oy+y*v->scale+0.5f); }

/* The felt is cached at the window resolution. Grain and side lighting are
   stable between frames, including while the cards are moving. */
static void background(HDC dc,const View *v) {
    HDC src;
    if (!cloth || cloth_w!=v->width || cloth_h!=v->height) {
        BITMAPINFO bi;
        unsigned *bits,noise=3729;
        int x,y;
        if (cloth) DeleteObject(cloth);
        cloth_w=v->width; cloth_h=v->height;
        memset(&bi,0,sizeof(bi));
        bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth=cloth_w; bi.bmiHeader.biHeight=-cloth_h;
        bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32;
        cloth=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&bits,NULL,0);
        if (!cloth) { FillRect(dc,&(RECT){0,0,cloth_w,cloth_h},(HBRUSH)GetStockObject(DKGRAY_BRUSH)); return; }
        for (y=0;y<cloth_h;++y) {
            float dy=(y/(float)cloth_h-.36f)*1.25f;
            for (x=0;x<cloth_w;++x) {
                float dx=(x/(float)cloth_w-.48f)*1.55f;
                float light=1.0f-dx*dx-dy*dy;
                int grain,r,g,b;
                noise=noise*1664525u+1013904223u;
                grain=(int)(noise>>29)-4+((x+y)%3==0);
                r=13+(int)(25*light)+grain; g=63+(int)(61*light)+grain; b=45+(int)(30*light)+grain;
                bits[(size_t)y*cloth_w+x]=(r<<16)|(g<<8)|b;
            }
        }
    }
    src=CreateCompatibleDC(dc);
    { HGDIOBJ old=SelectObject(src,cloth);
      BitBlt(dc,0,0,v->width,v->height,src,0,0,SRCCOPY);
      SelectObject(src,old); }
    DeleteDC(src);
}
static void label(HDC dc,const View *v,const wchar_t *s,int x,int y,int w,int h,
                  int sz,int weight,COLORREF color,UINT align,int serif) {
    RECT r={px(v,x),py(v,y),px(v,x+w),py(v,y+h)};
    HFONT font=CreateFontW(-(int)(sz*v->scale+.5f),0,0,0,weight,0,0,0,DEFAULT_CHARSET,
              OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,
              serif?L"Georgia":L"Segoe UI");
    HGDIOBJ old=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,RGB(18,66,45));
    OffsetRect(&r,0,1);
    DrawTextW(dc,s,-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    OffsetRect(&r,0,-1);
    SetTextColor(dc,color);
    DrawTextW(dc,s,-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
    SelectObject(dc,old); DeleteObject(font);
}
static void rule(HDC dc,const View *v,int x,int y,int w,COLORREF color) {
    RECT r={px(v,x),py(v,y),px(v,x+w),py(v,y)+1};
    HBRUSH b=CreateSolidBrush(color); FillRect(dc,&r,b); DeleteObject(b);
}
typedef struct { float x,y,w,h,angle; } Pose;
static Pose hand_pose(const Game *g,const View *v,int seat,int i) {
    int n=g->hands[seat].size;
    float k=i-(n-1)*.5f, frac=n>1 ? 2*k/(n-1):0;
    Pose p;
    if (seat==SOUTH) {
        p.w=92; p.h=131; p.x=480+k*42; p.y=496+9*frac*frac; p.angle=frac*.115f;
        if ((v->selected>>i)&1) p.y-=21;
        else if (v->hover==i || (v->keyboard && v->focus_card==i)) p.y-=7;
    } else if (seat==NORTH) {
        p.w=59; p.h=84; p.x=480+k*13.5f; p.y=54+6*frac*frac; p.angle=frac*.20f;
    } else {
        float sign=seat==WEST?1.0f:-1.0f;
        p.w=61; p.h=86; p.x=(seat==WEST?79.0f:881.0f)-sign*7*frac*frac;
        p.y=238+k*12; p.angle=sign*1.5708f+frac*.20f;
    }
    return p;
}
static Pose trick_pose(int seat) {
    static const Pose p[4]={{480,300,78,111,.035f},{404,252,78,111,-.09f},
                            {480,204,78,111,-.035f},{556,252,78,111,.09f}};
    return p[seat];
}
static void card(void *graphics,const View *v,int id,Pose p,void *ink) {
    FPoint q[3];
    float cs=(float)cos(p.angle),sn=(float)sin(p.angle);
    int i;
    for (i=0;i<3;++i) {
        float x=(i==1?.5f:-.5f)*p.w,y=(i==2?.5f:-.5f)*p.h;
        q[i].x=v->ox+(p.x+x*cs-y*sn)*v->scale;
        q[i].y=v->oy+(p.y+x*sn+y*cs)*v->scale;
    }
    GdipDrawImagePointsRect(graphics,deck_image,q,3,(float)(id%7*180),(float)(id/7*256),
                            180,256,2,ink,NULL,NULL);
}
int hit_card(const Game *g,const View *v,int x,int y) {
    int i;
    if (v->scale<=0) return -1;
    for (i=g->hands[SOUTH].size-1;i>=0;--i) {
        Pose p=hand_pose(g,v,SOUTH,i);
        float dx=(x-v->ox)/v->scale-p.x,dy=(y-v->oy)/v->scale-p.y;
        float cs=(float)cos(p.angle),sn=(float)sin(p.angle);
        if (fabs(dx*cs+dy*sn)<p.w*.47 && fabs(-dx*sn+dy*cs)<p.h*.47) return i;
    }
    return -1;
}
static void draw_cards(HDC dc,const Game *g,const View *v) {
    void *graphics=NULL;
    int s,i;
    if (GdipCreateFromHDC(dc,&graphics)) return;
    GdipSetInterpolationMode(graphics,7); GdipSetPixelOffsetMode(graphics,4);
    for (s=0;s<4;++s) {
        for (i=0;i<g->hands[s].size;++i) {
            int dim=s==SOUTH && g->phase==PLAY && g->turn==SOUTH && !legal(g,i);
            card(graphics,v,s==SOUTH?g->hands[s].cards[i]:41,hand_pose(g,v,s,i),dim?muted_ink:NULL);
        }
    }
    if (g->phase==AUCTION || g->phase==ALL_PASS) {
        for (i=0;i<5;++i) {
            Pose p={469+i*5.5f,229+i*.6f,83,118,(i-2)*.052f};
            card(graphics,v,41,p,NULL);
        }
    }
    for (i=0;i<g->played;++i) {
        int seat=(g->leader+i)%4;
        Pose p=trick_pose(seat);
        DWORD age=GetTickCount()-v->move_start;
        if (age<195 && i==g->played-1 && v->moving_card==g->trick[i] && seat==v->moving_seat) {
            Pose from=hand_pose(g,v,seat,g->hands[seat].size/2);
            float t=1-age/195.0f; t*=t;
            p.x+=(from.x-p.x)*t; p.y+=(from.y-p.y)*t; p.angle+=(from.angle-p.angle)*t;
        }
        card(graphics,v,g->trick[i],p,NULL);
    }
    GdipDeleteGraphics(graphics);
}
static void seats(HDC dc,const Game *g,const View *v) {
    int s;
    wchar_t buf[80];
    for (s=0;s<4;++s) {
        int cx=s==WEST?80:s==EAST?880:480;
        int y=s==SOUTH?557:s==NORTH?101:326;
        int active=(g->phase==AUCTION || g->phase==PLAY || g->phase==DISCARD || g->phase==NAME_TRUMP) && g->turn==s;
        label(dc,v,s==SOUTH?L"South  \x00b7  You":seat_names[s],cx-80,y,160,24,17,
              FW_SEMIBOLD,active?gold:white,DT_CENTER,0);
        if (s==SOUTH) continue;
        buf[0]=0;
        if (g->phase==AUCTION && g->bids[s]!=0) {
            if (g->bids[s]<0) lstrcpyW(buf,L"Pass");
            else wsprintfW(buf,L"Bid %d",g->bids[s]);
        } else if (g->bidder==s && g->phase!=AUCTION) wsprintfW(buf,L"Bid %d",g->bid);
        else if (s==NORTH) lstrcpyW(buf,L"Your partner");
        if (*buf) label(dc,v,buf,cx-80,y+23,160,19,13,FW_NORMAL,soft,DT_CENTER,0);
    }
}
static void scoreboard(HDC dc,const Game *g,const View *v) {
    wchar_t buf[80];
    label(dc,v,L"Score",24,14,145,24,18,FW_NORMAL,white,DT_LEFT,1);
    rule(dc,v,24,42,147,RGB(109,153,121));
    label(dc,v,L"You & North",24,47,112,22,14,FW_NORMAL,white,DT_LEFT,0);
    wsprintfW(buf,L"%d",g->score[0]); label(dc,v,buf,126,47,45,22,15,FW_SEMIBOLD,white,DT_RIGHT,0);
    label(dc,v,L"East & West",24,70,112,22,14,FW_NORMAL,white,DT_LEFT,0);
    wsprintfW(buf,L"%d",g->score[1]); label(dc,v,buf,126,70,45,22,15,FW_SEMIBOLD,white,DT_RIGHT,0);
    wsprintfW(buf,L"Hand %d",g->round);
    label(dc,v,buf,766,14,170,24,18,FW_NORMAL,white,DT_RIGHT,1);
    rule(dc,v,803,42,133,RGB(109,153,121));
    if (g->trump>=0) wsprintfW(buf,L"Trump   %s",suit_names[g->trump]);
    else wsprintfW(buf,L"Dealer   %s",seat_names[g->dealer]);
    label(dc,v,buf,745,47,191,22,14,FW_NORMAL,white,DT_RIGHT,0);
    if (g->bid) {
        wsprintfW(buf,L"%s bid %d",seat_names[g->bidder],g->bid);
        label(dc,v,buf,745,70,191,22,14,FW_NORMAL,soft,DT_RIGHT,0);
    }
}
static void center_info(HDC dc,const Game *g,const View *v) {
    wchar_t head[100]=L"",detail[160]=L"";
    int y=306, size=25;
    switch (g->phase) {
    case AUCTION:
        if (g->turn==SOUTH) lstrcpyW(head,L"Your bid");
        else wsprintfW(head,L"%s is bidding",seat_names[g->turn]);
        if (g->bid) wsprintfW(detail,L"%s holds the high bid at %d.",seat_names[g->bidder],g->bid);
        else lstrcpyW(detail,L"Opening bid 70   \x00b7   120 points in play");
        break;
    case ALL_PASS: lstrcpyW(head,L"Everyone passed"); lstrcpyW(detail,L"The next dealer will shuffle and deal again."); break;
    case DISCARD:
        y=248;
        if (g->turn==SOUTH) {
            lstrcpyW(head,L"Choose five cards for the nest");
            wsprintfW(detail,L"%d of 5 selected   \x00b7   Click a card to raise or lower it.",num_selected(v->selected));
        } else wsprintfW(head,L"%s is choosing the nest",seat_names[g->turn]);
        break;
    case NAME_TRUMP:
        y=248;
        if (g->turn==SOUTH) lstrcpyW(head,L"Choose the trump suit");
        else wsprintfW(head,L"%s is choosing trump",seat_names[g->turn]);
        wsprintfW(detail,L"The contract is %d points.",g->bid);
        break;
    case PLAY:
        y=361; size=21;
        if (g->turn==SOUTH) {
            lstrcpyW(head,g->played?L"Your turn":L"Your lead");
            if (g->played) wsprintfW(detail,L"%s led   \x00b7   Play a card from your hand.",suit_names[suit_of(g->trick[0],g->trump)]);
            else lstrcpyW(detail,L"Choose any card from your hand.");
        } else wsprintfW(head,L"%s to play",seat_names[g->turn]);
        break;
    case TRICK_WON:
        y=361; size=21;
        if (g->winner==SOUTH) lstrcpyW(head,L"You take the trick");
        else wsprintfW(head,L"%s takes the trick",seat_names[g->winner]);
        break;
    case HAND_OVER: case MATCH_OVER:
        y=177;
        if (g->phase==MATCH_OVER) lstrcpyW(head,g->score[0]>g->score[1]?L"You and North win!":L"East and West win");
        else wsprintfW(head,L"Hand %d complete",g->round);
        wsprintfW(detail,L"%s bid %d and %s the contract.",seat_names[g->bidder],g->bid,
                   g->change[g->bidder%2]<0?L"missed":L"made");
        label(dc,v,L"Captured",449,252,88,22,14,FW_NORMAL,soft,DT_RIGHT,0);
        label(dc,v,L"Scored",537,252,76,22,14,FW_NORMAL,soft,DT_RIGHT,0);
        rule(dc,v,348,279,265,RGB(124,163,133));
        { int side; for (side=0;side<2;++side) {
            wchar_t n[32]; int row=283+side*26;
            label(dc,v,side?L"East & West":L"You & North",348,row,109,25,16,FW_NORMAL,white,DT_LEFT,0);
            wsprintfW(n,L"%d",g->captured[side]); label(dc,v,n,459,row,78,25,16,FW_NORMAL,white,DT_RIGHT,0);
            wsprintfW(n,L"%d",g->change[side]); label(dc,v,n,537,row,76,25,16,FW_SEMIBOLD,gold,DT_RIGHT,0);
        } }
        break;
    }
    label(dc,v,head,166,y,628,34,size,FW_NORMAL,white,DT_CENTER,1);
    label(dc,v,detail,160,y+36,640,23,15,FW_NORMAL,soft,DT_CENTER,0);
}
void paint_table(HDC dc,const Game *g,const View *v) {
    wchar_t footer[120];
    if (v->width<1 || v->height<1) return;
    background(dc,v); draw_cards(dc,g,v); scoreboard(dc,g,v); seats(dc,g,v);
    center_info(dc,g,v);
    rule(dc,v,24,581,912,RGB(88,135,104));
    if (g->trump>=0) wsprintfW(footer,L"Trick %d of 9   \x00b7   Points taken:  %d to %d",
            g->completed<9?g->completed+1:9,g->captured[0],g->captured[1]);
    else lstrcpyW(footer,L"Partnership Rook");
    label(dc,v,footer,25,582,540,17,12,FW_NORMAL,soft,DT_LEFT,0);
    label(dc,v,L"Game to 300",752,582,183,17,12,FW_NORMAL,soft,DT_RIGHT,0);
}
