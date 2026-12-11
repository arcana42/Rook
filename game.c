#include "game.h"
#include <string.h>
#include <stdlib.h>

int rank_of(int c) { return c == JOKER ? 15 : 5 + c % 10; }
int suit_of(int c, int trump) { return c == JOKER ? trump : c / 10; }
int points(int c) {
    int r = rank_of(c);
    if (c == JOKER) return 20;
    if (r == 14 || r == 10) return 10;
    return r == 5 ? 5 : 0;
}
static unsigned random_word(Game *g) {
    unsigned x = g->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return g->rng = x;
}
static int compare_cards(const void *a, const void *b) {
    return *(const int *)a - *(const int *)b;
}
static void sort(Hand *h) { qsort(h->cards, h->size, sizeof(int), compare_cards); }
static void add(Hand *h, int c) { h->cards[h->size++] = c; }
static int take(Hand *h, int i) {
    int c = h->cards[i];
    --h->size;
    memmove(h->cards+i, h->cards+i+1, (h->size-i)*sizeof(int));
    return c;
}
void next_deal(Game *g) {
    int deck[DECK_SIZE], i, j, p, at = 0;
    int score[2] = { g->score[0], g->score[1] };
    int round = g->round+1, dealer = (g->dealer+1)%4;
    unsigned seed = g->rng;
    memset(g, 0, sizeof(*g));
    g->rng = seed; g->round = round; g->dealer = dealer;
    memcpy(g->score, score, sizeof(score));
    g->turn = (dealer+1)%4; g->bidder = g->trump = -1;
    for (i=0; i<DECK_SIZE; ++i) deck[i]=i;
    for (i=DECK_SIZE-1; i>0; --i) {
        int tmp = deck[i];
        j = random_word(g) % (i+1);
        deck[i]=deck[j]; deck[j]=tmp;
    }
    for (i=0; i<9; ++i) {
        for (p=1; p<=4; ++p) add(&g->hands[(dealer+p)%4], deck[at++]);
        if (i<5) add(&g->nest, deck[at++]);
    }
    for (p=0; p<4; ++p) sort(&g->hands[p]);
    g->phase = AUCTION;
}
void start_match(Game *g, unsigned seed) {
    memset(g, 0, sizeof(*g));
    g->rng = seed ? seed : 1;
    g->dealer = random_word(g)%4;
    next_deal(g);
}
int minimum_bid(const Game *g) { return g->bid ? g->bid+5 : 70; }
int offer(Game *g, int amount) {
    int i, active=0;
    if (g->phase != AUCTION) return 0;
    if (amount && (amount < minimum_bid(g) || amount > 120 || amount%5)) return 0;
    g->bids[g->turn] = amount ? amount : -1;
    if (amount) { g->bid = amount; g->bidder = g->turn; }
    for (i=0; i<4; ++i) active += g->bids[i]>=0;
    if (!active) { g->phase=ALL_PASS; return 1; }
    if (g->bidder>=0 && (active==1 || amount==120)) {
        Hand *h=&g->hands[g->bidder];
        for (i=0; i<5; ++i) add(h,g->nest.cards[i]);
        g->nest.size=0;
        sort(h);
        g->phase=DISCARD; g->turn=g->bidder;
    } else {
        do { g->turn=(g->turn+1)%4; } while (g->bids[g->turn]<0);
    }
    return 1;
}
int bury(Game *g, unsigned selection) {
    int i, count=0;
    Hand *h;
    if (g->phase!=DISCARD || selection>>14) return 0;
    h=&g->hands[g->bidder];
    for (i=0; i<h->size; ++i) count += (selection>>i)&1;
    if (count!=5) return 0;
    for (i=h->size-1; i>=0; --i)
        if (selection & (1u<<i)) add(&g->nest, take(h,i));
    g->phase=NAME_TRUMP;
    return 1;
}
int name_trump(Game *g, int suit) {
    if (g->phase!=NAME_TRUMP || suit<0 || suit>3) return 0;
    g->trump=suit; g->phase=PLAY; g->leader=g->turn=(g->dealer+1)%4;
    return 1;
}
int legal(const Game *g, int i) {
    const Hand *h=&g->hands[g->turn];
    int c, led, j;
    if (g->phase!=PLAY || i<0 || i>=h->size) return 0;
    c=h->cards[i];
    if (!g->played || c==JOKER) return 1;
    led=suit_of(g->trick[0],g->trump);
    if (suit_of(c,g->trump)==led) return 1;
    for (j=0; j<h->size; ++j)
        if (suit_of(h->cards[j],g->trump)==led) return 0;
    return 1;
}
static int strength(const Game *g, int c, int led) {
    int suit=suit_of(c,g->trump);
    return rank_of(c) + (suit==g->trump ? 40 : suit==led ? 20 : 0);
}
static int best_in_trick(const Game *g) {
    int i, best=0, led=suit_of(g->trick[0],g->trump);
    for (i=1; i<g->played; ++i)
        if (strength(g,g->trick[i],led)>strength(g,g->trick[best],led)) best=i;
    return best;
}
int play(Game *g, int i) {
    if (!legal(g,i)) return 0;
    g->trick[g->played++]=take(&g->hands[g->turn],i);
    g->turn=(g->turn+1)%4;
    if (g->played==4) {
        g->winner=(g->leader+best_in_trick(g))%4;
        g->phase=TRICK_WON;
    }
    return 1;
}
void collect(Game *g) {
    int i, side;
    if (g->phase!=TRICK_WON) return;
    side=g->winner%2;
    for (i=0; i<4; ++i) g->captured[side]+=points(g->trick[i]);
    memcpy(g->previous,g->trick,sizeof(g->previous));
    g->previous_leader=g->leader; g->previous_winner=g->winner;
    g->played=0; g->leader=g->turn=g->winner;
    if (++g->completed<9) { g->phase=PLAY; return; }
    for (i=0; i<5; ++i) g->captured[side]+=points(g->nest.cards[i]);
    for (i=0; i<2; ++i) {
        g->change[i]=g->captured[i];
        if (i==g->bidder%2 && g->change[i]<g->bid) g->change[i]=-g->bid;
        g->score[i]+=g->change[i];
    }
    g->phase=HAND_OVER;
    if ((g->score[0]>=300 || g->score[1]>=300) && g->score[0]!=g->score[1])
        g->phase=MATCH_OVER;
}

/* The computer evaluates only its own hand and cards on the table. */
static int preferred_suit(const Hand *h) {
    int s[4]={0}, i, best=0;
    for (i=0; i<h->size; ++i) {
        int c=h->cards[i];
        if (c!=JOKER) s[c/10]+=10+rank_of(c)/3+(rank_of(c)>=13 ? 4 : 0);
    }
    for (i=1; i<4; ++i) if (s[i]>s[best]) best=i;
    return best;
}
static int bid_limit(const Hand *h, int suit) {
    int value=44, i;
    for (i=0; i<h->size; ++i) {
        int c=h->cards[i], r=rank_of(c);
        if (c==JOKER) value+=19;
        else {
            if (c/10==suit) value+=5+(r>=12 ? 3 : 0);
            if (r==14) value+=8;
            if (r==13) value+=4;
        }
    }
    return value;
}
static unsigned discards(const Hand *h, int trump) {
    int step, i, n[4]={0};
    unsigned mask=0;
    for (i=0; i<h->size; ++i) if (h->cards[i]!=JOKER) ++n[h->cards[i]/10];
    for (step=0; step<5; ++step) {
        int best=-1, cost=10000;
        for (i=0; i<h->size; ++i) if (!(mask & (1u<<i))) {
            int c=h->cards[i], suit=suit_of(c,trump);
            int keep=rank_of(c)+n[suit]*3+points(c)+(suit==trump ? 40 : 0);
            if (c==JOKER) keep+=100;
            if (keep<cost) { cost=keep; best=i; }
        }
        mask |= 1u<<best;
        if (h->cards[best]!=JOKER) --n[h->cards[best]/10];
    }
    return mask;
}
static int choose_play(const Game *g) {
    const Hand *h=&g->hands[g->turn];
    int i, best=-1, best_score=-10000, led=-1, beating=0, partner=0, pot=0;
    if (g->played) {
        int top=best_in_trick(g);
        led=suit_of(g->trick[0],g->trump);
        beating=strength(g,g->trick[top],led);
        partner=((g->leader+top)%2)==(g->turn%2);
        for (i=0;i<g->played;++i) pot+=points(g->trick[i]);
    }
    for (i=0; i<h->size; ++i) if (legal(g,i)) {
        int c=h->cards[i], r=rank_of(c), s=suit_of(c,g->trump);
        int cost=r+(s==g->trump ? 12 : 0)+(c==JOKER ? 22 : 0);
        int score;
        if (!g->played) score=(r==14 ? 35 : 0)-points(c)-cost/2;
        else if (partner) score=points(c)*(g->played==3 ? 4 : 2)-cost;
        else if (strength(g,c,led)>beating)
            score=20+pot+points(c)-cost+(g->played<3 ? r : 0);
        else score=-cost-3*points(c);
        if (score>best_score) { best=i; best_score=score; }
    }
    return best;
}
void computer_move(Game *g) {
    Hand *h=&g->hands[g->turn];
    int suit, bid;
    switch (g->phase) {
    case AUCTION:
        suit=preferred_suit(h); bid=minimum_bid(g);
        if (bid>bid_limit(h,suit) || (g->bidder>=0 && g->bidder%2==g->turn%2))
            bid=0;
        offer(g,bid); break;
    case DISCARD: bury(g,discards(h,preferred_suit(h))); break;
    case NAME_TRUMP: name_trump(g,preferred_suit(h)); break;
    case PLAY: play(g,choose_play(g)); break;
    default: break;
    }
}
