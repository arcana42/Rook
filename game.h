#ifndef ROOK_GAME_H
#define ROOK_GAME_H

/* Seats run clockwise from South (the human). Opposite seats are partners.
   Cards 0..39 are grouped by suit and ordered 5..Ace. */
enum { SOUTH, WEST, NORTH, EAST };
enum { CLUBS, DIAMONDS, SPADES, HEARTS };
enum { JOKER = 40, DECK_SIZE = 41 };
typedef enum { AUCTION, ALL_PASS, DISCARD, NAME_TRUMP, PLAY, TRICK_WON,
               HAND_OVER, MATCH_OVER } Phase;
typedef struct { int cards[14], size; } Hand;
typedef struct {
    Phase phase;
    unsigned rng;
    int round, dealer, turn, bidder, bid, trump;
    int bids[4]; /* -1 passed, 0 has yet to bid */
    Hand hands[4], nest;
    int trick[4], leader, played, completed, winner;
    int previous[4], previous_leader, previous_winner;
    int captured[2], score[2], change[2];
} Game;

int rank_of(int card);
int suit_of(int card, int trump);
int points(int card);
void start_match(Game *g, unsigned seed);
void next_deal(Game *g);
int minimum_bid(const Game *g);
int offer(Game *g, int amount); /* zero passes */
int bury(Game *g, unsigned selection);
int name_trump(Game *g, int suit);
int legal(const Game *g, int hand_index);
int play(Game *g, int hand_index);
void collect(Game *g);
void computer_move(Game *g);
#endif
