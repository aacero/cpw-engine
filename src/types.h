#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

using U8  = std::uint8_t;
using S8  = std::int8_t;
using U16 = std::uint16_t;
using S16 = std::int16_t;
using U32 = std::uint32_t;
using S32 = std::int32_t;
using U64 = std::uint64_t;
using S64 = std::int64_t;

inline constexpr int INF       = 10000;
inline constexpr int INVALID   = 32767;
inline constexpr int MAX_DEPTH = 100;
inline constexpr int MAX_PLY   = 128;
inline constexpr int MAX_MOVES = 256;
inline constexpr int REP_STACK_SIZE = 1024;
inline constexpr U8  NO_TT_MOVE = 0xFF;
inline constexpr S8  NO_SQ      = -1;

/* Move ordering constants */
inline constexpr int SORT_KING = 400000000;
inline constexpr int SORT_HASH = 200000000;
inline constexpr int SORT_CAPT = 100000000;
inline constexpr int SORT_PROM =  90000000;
inline constexpr int SORT_KILL =  80000000;

inline constexpr const char* STARTFEN =
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

inline constexpr const char* VERSION_STRING = "1.2.0";

inline constexpr int BOOK_NONE   = 0;
inline constexpr int BOOK_NARROW = 1;
inline constexpr int BOOK_BROAD  = 2;

enum epiece : U8 {
    KING = 0,
    QUEEN,
    ROOK,
    BISHOP,
    KNIGHT,
    PAWN,
    PIECE_EMPTY
};

enum ecolor : U8 {
    WHITE = 0,
    BLACK = 1,
    COLOR_EMPTY = 2
};

enum esqare : int {
    A1 = 0,   B1, C1, D1, E1, F1, G1, H1,
    A2 = 16,  B2, C2, D2, E2, F2, G2, H2,
    A3 = 32,  B3, C3, D3, E3, F3, G3, H3,
    A4 = 48,  B4, C4, D4, E4, F4, G4, H4,
    A5 = 64,  B5, C5, D5, E5, F5, G5, H5,
    A6 = 80,  B6, C6, D6, E6, F6, G6, H6,
    A7 = 96,  B7, C7, D7, E7, F7, G7, H7,
    A8 = 112, B8, C8, D8, E8, F8, G8, H8
};

enum ecastle : U8 {
    CASTLE_WK = 1,
    CASTLE_WQ = 2,
    CASTLE_BK = 4,
    CASTLE_BQ = 8
};

enum emflag : U8 {
    MFLAG_NORMAL    = 0,
    MFLAG_CAPTURE   = 1,
    MFLAG_EPCAPTURE = 2,
    MFLAG_CASTLE    = 4,
    MFLAG_EP        = 8,
    MFLAG_PROMOTION = 16,
    MFLAG_NULLMOVE  = 32
};

enum eproto {
    PROTO_NOTHING,
    PROTO_XBOARD,
    PROTO_UCI
};

enum etimef : U8 {
    FTIME      = 1,
    FINC       = 2,
    FMOVESTOGO = 4,
    FDEPTH     = 8,
    FNODES     = 16,
    FMATE      = 32,
    FMOVETIME  = 64,
    FINFINITE  = 128
};

enum etask {
    TASK_NOTHING,
    TASK_SEARCH,
    TASK_PONDER
};

struct sboard {
    U8  pieces[128]{};
    U8  color[128]{};
    U8  stm = WHITE;       // side to move: 0 = white, 1 = black
    U8  castle = 0;        // 1 = shortW, 2 = longW, 4 = shortB, 8 = longB
    S8  ep = NO_SQ;        // en passant square (-1 if none)
    U8  ply = 0;           // halfmove clock for 50-move rule
    U64 hash = 0;
    U64 phash = 0;
    int rep_index = 0;
    U64 rep_stack[REP_STACK_SIZE]{};
    S8  king_loc[2]{NO_SQ, NO_SQ};
    int pcsq_mg[2]{};
    int pcsq_eg[2]{};
    int piece_material[2]{};
    int pawn_material[2]{};
    U8  piece_cnt[2][6]{};
    U8  pawns_on_file[2][8]{};
    U8  pawns_on_rank[2][8]{};
    U8  pawn_ctrl[2][128]{};
};

struct smove {
    U8  id = 0;
    U8  from = 0;
    U8  to = 0;
    U8  piece_from = PIECE_EMPTY;
    U8  piece_to = PIECE_EMPTY;
    U8  piece_cap = PIECE_EMPTY;
    U8  flags = MFLAG_NORMAL;
    U8  castle = 0;
    U8  ply = 0;
    S8  ep = NO_SQ;
    int score = 0;
};

struct sSearchDriver {
    int   myside = WHITE;
    U8    depth = 0;
    int   history[2][128][128]{};
    int   cutoff[2][128][128]{};
    smove killers[MAX_PLY][2]{};
    U64   nodes = 0;
    S64   movetime = 0;
    U64   q_nodes = 0;
    S64   starttime = 0;
};

struct structtime {
    S64 time[2]{};
    S64 inc[2]{};
    int movestogo = 0;
    int depth = 0;
    U64 nodes = 0;
    int mate = 0;
    S64 movetime = 0;
    U8  flags = 0;
};

struct s_options {
    bool ponder = true;
};

struct s_eval_data {
    int PIECE_VALUE[6]{};
    int SORT_VALUE[6]{};

    int mgPst[6][2][128]{};
    int egPst[6][2][128]{};

    int weak_pawn[2][128]{};
    int passed_pawn[2][128]{};
    int protected_passer[2][128]{};

    int sqNearK[2][128][128]{};

    int BISHOP_PAIR = 0;
    int P_KNIGHT_PAIR = 0;
    int P_ROOK_PAIR = 0;
    int ROOK_OPEN = 0;
    int ROOK_HALF = 0;
    int P_BISHOP_TRAPPED_A7 = 0;
    int P_BISHOP_TRAPPED_A6 = 0;
    int P_KNIGHT_TRAPPED_A8 = 0;
    int P_KNIGHT_TRAPPED_A7 = 0;
    int P_BLOCK_CENTRAL_PAWN = 0;
    int P_KING_BLOCKS_ROOK = 0;

    int SHIELD_2 = 0;
    int SHIELD_3 = 0;
    int P_NO_SHIELD = 0;

    int RETURNING_BISHOP = 0;
    int P_C3_KNIGHT = 0;
    int P_NO_FIANCHETTO = 0;
    int FIANCHETTO = 0;
    int TEMPO = 0;
    int ENDGAME_MAT = 0;
};

extern sboard        b;
extern sSearchDriver sd;
extern etask         task;
extern eproto        mode;
extern structtime    chronos;
extern s_options     options;
extern s_eval_data   e;
extern bool          time_over;
extern bool          should_quit;
extern bool          bench_mode;

extern const S8   vector[5][8];
extern const bool slide[5];
extern const int  vectors[5];
