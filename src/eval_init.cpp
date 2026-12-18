#include "eval.h"
#include "0x88_math.h"

#include <charconv>
#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>

s_eval_data e;

namespace {

constexpr int index_white[64] = {
    A8, B8, C8, D8, E8, F8, G8, H8,
    A7, B7, C7, D7, E7, F7, G7, H7,
    A6, B6, C6, D6, E6, F6, G6, H6,
    A5, B5, C5, D5, E5, F5, G5, H5,
    A4, B4, C4, D4, E4, F4, G4, H4,
    A3, B3, C3, D3, E3, F3, G3, H3,
    A2, B2, C2, D2, E2, F2, G2, H2,
    A1, B1, C1, D1, E1, F1, G1, H1
};

constexpr int index_black[64] = {
    A1, B1, C1, D1, E1, F1, G1, H1,
    A2, B2, C2, D2, E2, F2, G2, H2,
    A3, B3, C3, D3, E3, F3, G3, H3,
    A4, B4, C4, D4, E4, F4, G4, H4,
    A5, B5, C5, D5, E5, F5, G5, H5,
    A6, B6, C6, D6, E6, F6, G6, H6,
    A7, B7, C7, D7, E7, F7, G7, H7,
    A8, B8, C8, D8, E8, F8, G8, H8
};

constexpr int pawn_pcsq_mg[64] = {
     0,   0,   0,   0,   0,   0,   0,   0,
    -6,  -4,   1,   1,   1,   1,  -4,  -6,
    -6,  -4,   1,   2,   2,   1,  -4,  -6,
    -6,  -4,   2,   8,   8,   2,  -4,  -6,
    -6,  -4,   5,  10,  10,   5,  -4,  -6,
    -4,  -4,   1,   5,   5,   1,  -4,  -4,
    -6,  -4,   1, -24, -24,   1,  -4,  -6,
     0,   0,   0,   0,   0,   0,   0,   0
};

constexpr int pawn_pcsq_eg[64] = {
     0,   0,   0,   0,   0,   0,   0,   0,
    -6,  -4,   1,   1,   1,   1,  -4,  -6,
    -6,  -4,   1,   2,   2,   1,  -4,  -6,
    -6,  -4,   2,   8,   8,   2,  -4,  -6,
    -6,  -4,   5,  10,  10,   5,  -4,  -6,
    -4,  -4,   1,   5,   5,   1,  -4,  -4,
    -6,  -4,   1, -24, -24,   1,  -4,  -6,
     0,   0,   0,   0,   0,   0,   0,   0
};

constexpr int knight_pcsq_mg[64] = {
    -8,  -8,  -8,  -8,  -8,  -8,  -8,  -8,
    -8,   0,   0,   0,   0,   0,   0,  -8,
    -8,   0,   4,   6,   6,   4,   0,  -8,
    -8,   0,   6,   8,   8,   6,   0,  -8,
    -8,   0,   6,   8,   8,   6,   0,  -8,
    -8,   0,   4,   6,   6,   4,   0,  -8,
    -8,   0,   1,   2,   2,   1,   0,  -8,
   -16, -12,  -8,  -8,  -8,  -8, -12, -16
};

constexpr int knight_pcsq_eg[64] = {
    -8,  -8,  -8,  -8,  -8,  -8,  -8,  -8,
    -8,   0,   0,   0,   0,   0,   0,  -8,
    -8,   0,   4,   6,   6,   4,   0,  -8,
    -8,   0,   6,   8,   8,   6,   0,  -8,
    -8,   0,   6,   8,   8,   6,   0,  -8,
    -8,   0,   4,   6,   6,   4,   0,  -8,
    -8,   0,   1,   2,   2,   1,   0,  -8,
   -16, -12,  -8,  -8,  -8,  -8, -12, -16
};

constexpr int bishop_pcsq_mg[64] = {
    -4,  -4,  -4,  -4,  -4,  -4,  -4,  -4,
    -4,   0,   0,   0,   0,   0,   0,  -4,
    -4,   0,   2,   4,   4,   2,   0,  -4,
    -4,   0,   4,   6,   6,   4,   0,  -4,
    -4,   0,   4,   6,   6,   4,   0,  -4,
    -4,   1,   2,   4,   4,   2,   1,  -4,
    -4,   2,   1,   1,   1,   1,   2,  -4,
    -4,  -4, -12,  -4,  -4, -12,  -4,  -4
};

constexpr int bishop_pcsq_eg[64] = {
    -4,  -4,  -4,  -4,  -4,  -4,  -4,  -4,
    -4,   0,   0,   0,   0,   0,   0,  -4,
    -4,   0,   2,   4,   4,   2,   0,  -4,
    -4,   0,   4,   6,   6,   4,   0,  -4,
    -4,   0,   4,   6,   6,   4,   0,  -4,
    -4,   1,   2,   4,   4,   2,   1,  -4,
    -4,   2,   1,   1,   1,   1,   2,  -4,
    -4,  -4, -12,  -4,  -4, -12,  -4,  -4
};

constexpr int rook_pcsq_mg[64] = {
     5,   5,   5,   5,   5,   5,   5,   5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
     0,   0,   0,   2,   2,   0,   0,   0
};

constexpr int rook_pcsq_eg[64] = {
     5,   5,   5,   5,   5,   5,   5,   5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
     0,   0,   0,   2,   2,   0,   0,   0
};

constexpr int queen_pcsq_mg[64] = {
     0,   0,   0,   0,   0,   0,   0,   0,
     0,   0,   1,   1,   1,   1,   0,   0,
     0,   0,   1,   2,   2,   1,   0,   0,
     0,   0,   2,   3,   3,   2,   0,   0,
     0,   0,   2,   3,   3,   2,   0,   0,
     0,   0,   1,   2,   2,   1,   0,   0,
     0,   0,   1,   1,   1,   1,   0,   0,
    -5,  -5,  -5,  -5,  -5,  -5,  -5,  -5
};

constexpr int queen_pcsq_eg[64] = {
     0,   0,   0,   0,   0,   0,   0,   0,
     0,   0,   1,   1,   1,   1,   0,   0,
     0,   0,   1,   2,   2,   1,   0,   0,
     0,   0,   2,   3,   3,   2,   0,   0,
     0,   0,   2,   3,   3,   2,   0,   0,
     0,   0,   1,   2,   2,   1,   0,   0,
     0,   0,   1,   1,   1,   1,   0,   0,
    -5,  -5,  -5,  -5,  -5,  -5,  -5,  -5
};

constexpr int king_pcsq_mg[64] = {
   -40, -30, -50, -70, -70, -50, -30, -40,
   -30, -20, -40, -60, -60, -40, -20, -30,
   -20, -10, -30, -50, -50, -30, -10, -20,
   -10,   0, -20, -40, -40, -20,   0, -10,
     0,  10, -10, -30, -30, -10,  10,   0,
    10,  20,   0, -20, -20,   0,  20,  10,
    30,  40,  20,   0,   0,  20,  40,  30,
    40,  50,  30,  10,  10,  30,  50,  40
};

constexpr int king_pcsq_eg[64] = {
   -72, -48, -36, -24, -24, -36, -48, -72,
   -48, -24, -12,   0,   0, -12, -24, -48,
   -36, -12,   0,  12,  12,   0, -12, -36,
   -24,   0,  12,  24,  24,  12,   0, -24,
   -24,   0,  12,  24,  24,  12,   0, -24,
   -36, -12,   0,  12,  12,   0, -12, -36,
   -48, -24, -12,   0,   0, -12, -24, -48,
   -72, -48, -36, -24, -24, -36, -48, -72
};

constexpr int weak_pawn_pcsq[64] = {
     0,   0,   0,   0,   0,   0,   0,   0,
   -10, -12, -14, -16, -16, -14, -12, -10,
   -10, -12, -14, -16, -16, -14, -12, -10,
   -10, -12, -14, -16, -16, -14, -12, -10,
   -10, -12, -14, -16, -16, -14, -12, -10,
   -10, -12, -14, -16, -16, -14, -12, -10,
   -10, -12, -14, -16, -16, -14, -12, -10,
     0,   0,   0,   0,   0,   0,   0,   0
};

constexpr int passed_pawn_pcsq[64] = {
     0,   0,   0,   0,   0,   0,   0,   0,
   140, 140, 140, 140, 140, 140, 140, 140,
    92,  92,  92,  92,  92,  92,  92,  92,
    56,  56,  56,  56,  56,  56,  56,  56,
    32,  32,  32,  32,  32,  32,  32,  32,
    20,  20,  20,  20,  20,  20,  20,  20,
    20,  20,  20,  20,  20,  20,  20,  20,
     0,   0,   0,   0,   0,   0,   0,   0
};

bool parse_int_token(std::string_view sv, int& out) {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) {
        sv.remove_prefix(1);
    }
    int parsed = 0;
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), parsed);
    if (ec != std::errc{}) return false;
    out = parsed;
    return true;
}

} // namespace

void setDefaultEval() {
    setBasicValues();
    setSquaresNearKing();
    setPcsq();
    readIniFile();
    correctValues();
}

void setBasicValues() {
    e.PIECE_VALUE[KING]   = 0;
    e.PIECE_VALUE[QUEEN]  = 975;
    e.PIECE_VALUE[ROOK]   = 500;
    e.PIECE_VALUE[BISHOP] = 335;
    e.PIECE_VALUE[KNIGHT] = 325;
    e.PIECE_VALUE[PAWN]   = 100;

    e.BISHOP_PAIR   = 30;
    e.P_KNIGHT_PAIR = 8;
    e.P_ROOK_PAIR   = 16;

    for (int i = 0; i < 6; ++i) {
        e.SORT_VALUE[i] = e.PIECE_VALUE[i];
    }
    e.SORT_VALUE[KING] = SORT_KING;

    /* trapped and blocked pieces */
    e.P_KING_BLOCKS_ROOK   = 24;
    e.P_BLOCK_CENTRAL_PAWN = 24;
    e.P_BISHOP_TRAPPED_A7  = 150;
    e.P_BISHOP_TRAPPED_A6  = 50;
    e.P_KNIGHT_TRAPPED_A8  = 150;
    e.P_KNIGHT_TRAPPED_A7  = 100;

    /* minor penalties */
    e.P_C3_KNIGHT     = 5;
    e.P_NO_FIANCHETTO = 4;

    /* king's defence */
    e.SHIELD_2    = 10;
    e.SHIELD_3    = 5;
    e.P_NO_SHIELD = 10;

    /* minor bonuses */
    e.ROOK_OPEN        = 10;
    e.ROOK_HALF        = 5;
    e.RETURNING_BISHOP = 20;
    e.FIANCHETTO       = 4;
    e.TEMPO            = 10;

    e.ENDGAME_MAT = 1300;
}

void setSquaresNearKing() {
    for (int i = 0; i < 128; ++i) {
        for (int j = 0; j < 128; ++j) {
            e.sqNearK[WHITE][i][j] = 0;
            e.sqNearK[BLACK][i][j] = 0;

            if (IS_SQ(i) && IS_SQ(j)) {
                /* ring around both kings */
                if (j == i + NORTH || j == i + SOUTH
                 || j == i + EAST  || j == i + WEST
                 || j == i + NW    || j == i + NE
                 || j == i + SW    || j == i + SE) {
                    e.sqNearK[WHITE][i][j] = 1;
                    e.sqNearK[BLACK][i][j] = 1;
                }

                /* squares in front of the white king ring */
                if (j == i + NORTH + NORTH
                 || j == i + NORTH + NE
                 || j == i + NORTH + NW) {
                    e.sqNearK[WHITE][i][j] = 1;
                }

                /* squares in front of the black king ring */
                if (j == i + SOUTH + SOUTH
                 || j == i + SOUTH + SE
                 || j == i + SOUTH + SW) {
                    e.sqNearK[BLACK][i][j] = 1;
                }
            }
        }
    }
}

void setPcsq() {
    for (int i = 0; i < 64; ++i) {
        const int wsq = index_white[i];
        const int bsq = index_black[i];

        e.weak_pawn[WHITE][wsq] = weak_pawn_pcsq[i];
        e.weak_pawn[BLACK][bsq] = weak_pawn_pcsq[i];
        e.passed_pawn[WHITE][wsq] = passed_pawn_pcsq[i];
        e.passed_pawn[BLACK][bsq] = passed_pawn_pcsq[i];

        e.protected_passer[WHITE][wsq] = (passed_pawn_pcsq[i] * 10) / 8;
        e.protected_passer[BLACK][bsq] = (passed_pawn_pcsq[i] * 10) / 8;

        e.mgPst[PAWN][WHITE][wsq]   = pawn_pcsq_mg[i];
        e.mgPst[PAWN][BLACK][bsq]   = pawn_pcsq_mg[i];
        e.mgPst[KNIGHT][WHITE][wsq] = knight_pcsq_mg[i];
        e.mgPst[KNIGHT][BLACK][bsq] = knight_pcsq_mg[i];
        e.mgPst[BISHOP][WHITE][wsq] = bishop_pcsq_mg[i];
        e.mgPst[BISHOP][BLACK][bsq] = bishop_pcsq_mg[i];
        e.mgPst[ROOK][WHITE][wsq]   = rook_pcsq_mg[i];
        e.mgPst[ROOK][BLACK][bsq]   = rook_pcsq_mg[i];
        e.mgPst[QUEEN][WHITE][wsq]  = queen_pcsq_mg[i];
        e.mgPst[QUEEN][BLACK][bsq]  = queen_pcsq_mg[i];
        e.mgPst[KING][WHITE][wsq]   = king_pcsq_mg[i];
        e.mgPst[KING][BLACK][bsq]   = king_pcsq_mg[i];

        e.egPst[PAWN][WHITE][wsq]   = pawn_pcsq_eg[i];
        e.egPst[PAWN][BLACK][bsq]   = pawn_pcsq_eg[i];
        e.egPst[KNIGHT][WHITE][wsq] = knight_pcsq_eg[i];
        e.egPst[KNIGHT][BLACK][bsq] = knight_pcsq_eg[i];
        e.egPst[BISHOP][WHITE][wsq] = bishop_pcsq_eg[i];
        e.egPst[BISHOP][BLACK][bsq] = bishop_pcsq_eg[i];
        e.egPst[ROOK][WHITE][wsq]   = rook_pcsq_eg[i];
        e.egPst[ROOK][BLACK][bsq]   = rook_pcsq_eg[i];
        e.egPst[QUEEN][WHITE][wsq]  = queen_pcsq_eg[i];
        e.egPst[QUEEN][BLACK][bsq]  = queen_pcsq_eg[i];
        e.egPst[KING][WHITE][wsq]   = king_pcsq_eg[i];
        e.egPst[KING][BLACK][bsq]   = king_pcsq_eg[i];
    }
}

void correctValues() {
    if (e.PIECE_VALUE[BISHOP] == e.PIECE_VALUE[KNIGHT]) {
        ++e.PIECE_VALUE[BISHOP];
    }
    for (int i = 0; i < 6; ++i) {
        e.SORT_VALUE[i] = e.PIECE_VALUE[i];
    }
    e.SORT_VALUE[KING] = SORT_KING;
}

void readIniFile() {
    std::ifstream file("cpw.ini");
    if (!file.is_open()) {
        return;
    }

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == ';') continue;
        processIniString(line);
    }
}

void processIniString(std::string_view line) {
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
        line.remove_prefix(1);
    }
    const std::size_t sep = line.find_first_of(" \t");
    if (sep == std::string_view::npos) return;

    const std::string_view key = line.substr(0, sep);
    const std::string_view rest = line.substr(sep + 1);
    int val = 0;
    if (!parse_int_token(rest, val)) return;

    struct Entry {
        std::string_view name;
        int* target;
    };

    const Entry table[] = {
        {"PAWN_VALUE",                   &e.PIECE_VALUE[PAWN]},
        {"KNIGHT_VALUE",                 &e.PIECE_VALUE[KNIGHT]},
        {"BISHOP_VALUE",                 &e.PIECE_VALUE[BISHOP]},
        {"ROOK_VALUE",                   &e.PIECE_VALUE[ROOK]},
        {"QUEEN_VALUE",                  &e.PIECE_VALUE[QUEEN]},
        {"BISHOP_PAIR",                  &e.BISHOP_PAIR},
        {"PENALTY_KNIGHT_PAIR",          &e.P_KNIGHT_PAIR},
        {"PENALTY_ROOK_PAIR",            &e.P_ROOK_PAIR},
        {"SHIELD_2",                     &e.SHIELD_2},
        {"SHIELD_3",                     &e.SHIELD_3},
        {"PENALTY_NO_SHIELD",            &e.P_NO_SHIELD},
        {"PENALTY_BISHOP_TRAPPED_A7",    &e.P_BISHOP_TRAPPED_A7},
        {"PENALTY_BISHOP_TRAPPED_A6",    &e.P_BISHOP_TRAPPED_A6},
        {"PENALTY_KNIGHT_TRAPPED_A8",    &e.P_KNIGHT_TRAPPED_A8},
        {"PENALTY_KNIGHT_TRAPPED_A7",    &e.P_KNIGHT_TRAPPED_A7},
        {"PENALTY_KING_BLOCKS_ROOK",     &e.P_KING_BLOCKS_ROOK},
        {"PENALTY_BLOCKED_CENTRAL_PAWN", &e.P_BLOCK_CENTRAL_PAWN},
        {"PENALTY_KNIGHT_BLOCKS_C",      &e.P_C3_KNIGHT},
        {"PENALTY_NO_FIANCHETTO",        &e.P_NO_FIANCHETTO},
        {"ROOK_OPEN",                    &e.ROOK_OPEN},
        {"ROOK_HALF_OPEN",               &e.ROOK_HALF},
        {"FIANCHETTO",                   &e.FIANCHETTO},
        {"RETURNING_BISHOP",             &e.RETURNING_BISHOP},
        {"TEMPO",                        &e.TEMPO},
        {"ENDGAME_MATERIAL",             &e.ENDGAME_MAT},
    };

    for (const auto& entry : table) {
        if (key == entry.name) {
            *entry.target = val;
            return;
        }
    }
}
