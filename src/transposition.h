#pragma once

#include "types.h"
#include <cstddef>

struct szobrist {
    U64 piecesquare[6][2][128]{};
    U64 color = 0;
    U64 castling[16]{};
    U64 ep[128]{};
};

enum ettflag : U8 {
    TT_EXACT = 0,
    TT_ALPHA = 1,
    TT_BETA  = 2
};

struct stt_entry {
    U64 hash = 0;
    int val = 0;
    U8  depth = 0;
    U8  flags = 0;
    U8  bestmove = NO_TT_MOVE;
};

struct spawntt_entry {
    U64 hash = 0;
    int val = 0;
};

struct sevaltt_entry {
    U64 hash = 0;
    int val = 0;
};

extern szobrist zobrist;

U64  rand64();
int  tt_init();
int  tt_setsize(std::size_t size_bytes);
void tt_clear();
void tt_prefetch(U64 hash);
int  tt_probe(U8 depth, int alpha, int beta, U8* best);
void tt_save(U8 depth, int val, U8 flags, U8 best);

int  ttpawn_setsize(std::size_t size_bytes);
void ttpawn_clear();
int  ttpawn_probe();
void ttpawn_save(int val);

int  tteval_setsize(std::size_t size_bytes);
void tteval_clear();
int  tteval_probe();
void tteval_save(int val);
