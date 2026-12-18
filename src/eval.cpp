#include "eval.h"
#include "0x88_math.h"
#include "transposition.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {

constexpr int seventh[2] = {ROW(A7), ROW(A2)};
constexpr int eighth[2]  = {ROW(A8), ROW(A1)};
constexpr int stepFwd[2] = {NORTH, SOUTH};
constexpr int stepBck[2] = {SOUTH, NORTH};

constexpr int inv_sq[128] = {
    A8, B8, C8, D8, E8, F8, G8, H8, -1, -1, -1, -1, -1, -1, -1, -1,
    A7, B7, C7, D7, E7, F7, G7, H7, -1, -1, -1, -1, -1, -1, -1, -1,
    A6, B6, C6, D6, E6, F6, G6, H6, -1, -1, -1, -1, -1, -1, -1, -1,
    A5, B5, C5, D5, E5, F5, G5, H5, -1, -1, -1, -1, -1, -1, -1, -1,
    A4, B4, C4, D4, E4, F4, G4, H4, -1, -1, -1, -1, -1, -1, -1, -1,
    A3, B3, C3, D3, E3, F3, G3, H3, -1, -1, -1, -1, -1, -1, -1, -1,
    A2, B2, C2, D2, E2, F2, G2, H2, -1, -1, -1, -1, -1, -1, -1, -1,
    A1, B1, C1, D1, E1, F1, G1, H1, -1, -1, -1, -1, -1, -1, -1, -1
};

[[nodiscard]] constexpr int rel_sq(U8 cl, int sq) noexcept {
    return cl == WHITE ? sq : inv_sq[sq];
}

/* adjustments of piece value based on the number of own pawns */
constexpr int n_adj[9] = {-20, -16, -12, -8, -4, 0,  4,  8, 12};
constexpr int r_adj[9] = { 15,  12,   9,  6,  3, 0, -3, -6, -9};

constexpr int SafetyTable[100] = {
      0,   0,   1,   2,   3,   5,   7,   9,  12,  15,
     18,  22,  26,  30,  35,  39,  44,  50,  56,  62,
     68,  75,  82,  85,  89,  97, 105, 113, 122, 131,
    140, 150, 169, 180, 191, 202, 213, 225, 237, 248,
    260, 272, 283, 295, 307, 319, 330, 342, 354, 366,
    377, 389, 401, 412, 424, 436, 448, 459, 471, 483,
    494, 500, 500, 500, 500, 500, 500, 500, 500, 500,
    500, 500, 500, 500, 500, 500, 500, 500, 500, 500,
    500, 500, 500, 500, 500, 500, 500, 500, 500, 500,
    500, 500, 500, 500, 500, 500, 500, 500, 500, 500
};

struct eval_vector {
    int gamePhase = 0;
    int mgMob[2]{};
    int egMob[2]{};
    int attCnt[2]{};
    int attWeight[2]{};
    int mgTropism[2]{};
    int egTropism[2]{};
    int kingShield[2]{};
    int adjustMaterial[2]{};
    int blockages[2]{};
    int positionalThemes[2]{};
} v;

bool isPawnSupported(int sq, U8 side) noexcept {
    const int step = (side == WHITE) ? SOUTH : NORTH;

    if (IS_SQ(sq + WEST) && isPiece(side, PAWN, sq + WEST)) return true;
    if (IS_SQ(sq + EAST) && isPiece(side, PAWN, sq + EAST)) return true;
    if (IS_SQ(sq + step + WEST) && isPiece(side, PAWN, sq + step + WEST)) return true;
    if (IS_SQ(sq + step + EAST) && isPiece(side, PAWN, sq + step + EAST)) return true;

    return false;
}

int EvalPawn(int sq, U8 side) noexcept {
    int result = 0;
    bool flagIsPassed = true;
    bool flagIsWeak = true;
    bool flagIsOpposed = false;
    const U8 opp = static_cast<U8>(side ^ 1);

    if (b.pawn_ctrl[opp][sq]) {
        flagIsPassed = false;
    }

    int nextSq = sq + stepFwd[side];
    while (IS_SQ(nextSq)) {
        if (b.pieces[nextSq] == PAWN) {
            flagIsPassed = false;
            if (b.color[nextSq] == side) {
                result -= 20;
            } else {
                flagIsOpposed = true;
            }
        }
        if (b.pawn_ctrl[opp][nextSq]) {
            flagIsPassed = false;
        }
        nextSq += stepFwd[side];
    }

    nextSq = sq + stepFwd[side];
    while (IS_SQ(nextSq)) {
        if (b.pawn_ctrl[side][nextSq]) {
            flagIsWeak = false;
            break;
        }
        nextSq += stepBck[side];
    }

    if (flagIsPassed) {
        if (isPawnSupported(sq, side)) {
            result += e.protected_passer[side][sq];
        } else {
            result += e.passed_pawn[side][sq];
        }
    }

    if (flagIsWeak) {
        result += e.weak_pawn[side][sq];
        if (!flagIsOpposed) {
            result -= 4;
        }
    }

    return result;
}

int evalPawnStructure() noexcept {
    int result = 0;

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            const int sq = SET_SQ(row, col);
            if (b.pieces[sq] == PAWN) {
                if (b.color[sq] == WHITE) result += EvalPawn(sq, WHITE);
                else                      result -= EvalPawn(sq, BLACK);
            }
        }
    }

    return result;
}

int getPawnScore() {
    const int probeval = ttpawn_probe();
    if (probeval != INVALID) {
        return probeval;
    }

    const int result = evalPawnStructure();
    ttpawn_save(result);
    return result;
}

void EvalKnight(int sq, U8 side) noexcept {
    int att = 0;
    int mob = 0;
    const U8 opp = static_cast<U8>(side ^ 1);
    const int opp_king = b.king_loc[opp];

    for (int dir = 0; dir < 8; ++dir) {
        const int pos = sq + vector[KNIGHT][dir];
        if (IS_SQ(pos) && b.color[pos] != side) {
            if (!b.pawn_ctrl[opp][pos]) ++mob;
            if (IS_SQ(opp_king) && e.sqNearK[opp][opp_king][pos]) ++att;
        }
    }

    v.mgMob[side] += 4 * (mob - 4);
    v.egMob[side] += 4 * (mob - 4);

    if (att) {
        v.attCnt[side]++;
        v.attWeight[side] += 2 * att;
    }

    if (IS_SQ(opp_king)) {
        const int tropism = getTropism(sq, opp_king);
        v.mgTropism[side] += 3 * tropism;
        v.egTropism[side] += 3 * tropism;
    }
}

void EvalBishop(int sq, U8 side) noexcept {
    int att = 0;
    int mob = 0;
    const U8 opp = static_cast<U8>(side ^ 1);
    const int opp_king = b.king_loc[opp];

    for (int dir = 0; dir < vectors[BISHOP]; ++dir) {
        for (int pos = sq;;) {
            pos += vector[BISHOP][dir];
            if (!IS_SQ(pos)) break;

            if (b.pieces[pos] == PIECE_EMPTY) {
                if (!b.pawn_ctrl[opp][pos]) ++mob;
                if (IS_SQ(opp_king) && e.sqNearK[opp][opp_king][pos]) ++att;
            } else {
                if (b.color[pos] != side) {
                    ++mob;
                    if (IS_SQ(opp_king) && e.sqNearK[opp][opp_king][pos]) ++att;
                }
                break;
            }
        }
    }

    v.mgMob[side] += 3 * (mob - 7);
    v.egMob[side] += 3 * (mob - 7);

    if (att) {
        v.attCnt[side]++;
        v.attWeight[side] += 2 * att;
    }

    if (IS_SQ(opp_king)) {
        const int tropism = getTropism(sq, opp_king);
        v.mgTropism[side] += 2 * tropism;
        v.egTropism[side] += 1 * tropism;
    }
}

void EvalRook(int sq, U8 side) noexcept {
    int att = 0;
    int mob = 0;
    const U8 opp = static_cast<U8>(side ^ 1);
    const int opp_king = b.king_loc[opp];

    if (ROW(sq) == seventh[side]
     && (b.pawns_on_rank[opp][seventh[side]]
      || (IS_SQ(opp_king) && ROW(opp_king) == eighth[side]))) {
        v.mgMob[side] += 20;
        v.egMob[side] += 30;
    }

    if (b.pawns_on_file[side][COL(sq)] == 0) {
        if (b.pawns_on_file[opp][COL(sq)] == 0) {
            v.mgMob[side] += e.ROOK_OPEN;
            v.egMob[side] += e.ROOK_OPEN;
            if (IS_SQ(opp_king) && std::abs(COL(sq) - COL(opp_king)) < 2) {
                v.attWeight[side] += 1;
            }
        } else {
            v.mgMob[side] += e.ROOK_HALF;
            v.egMob[side] += e.ROOK_HALF;
            if (IS_SQ(opp_king) && std::abs(COL(sq) - COL(opp_king)) < 2) {
                v.attWeight[side] += 2;
            }
        }
    }

    for (int dir = 0; dir < vectors[ROOK]; ++dir) {
        for (int pos = sq;;) {
            pos += vector[ROOK][dir];
            if (!IS_SQ(pos)) break;

            if (b.pieces[pos] == PIECE_EMPTY) {
                ++mob;
                if (IS_SQ(opp_king) && e.sqNearK[opp][opp_king][pos]) ++att;
            } else {
                if (b.color[pos] != side) {
                    ++mob;
                    if (IS_SQ(opp_king) && e.sqNearK[opp][opp_king][pos]) ++att;
                }
                break;
            }
        }
    }

    v.mgMob[side] += 2 * (mob - 7);
    v.egMob[side] += 4 * (mob - 7);

    if (att) {
        v.attCnt[side]++;
        v.attWeight[side] += 3 * att;
    }

    if (IS_SQ(opp_king)) {
        const int tropism = getTropism(sq, opp_king);
        v.mgTropism[side] += 2 * tropism;
        v.egTropism[side] += 1 * tropism;
    }
}

void EvalQueen(int sq, U8 side) noexcept {
    int att = 0;
    int mob = 0;
    const U8 opp = static_cast<U8>(side ^ 1);
    const int opp_king = b.king_loc[opp];

    if (ROW(sq) == seventh[side]
     && (b.pawns_on_rank[opp][seventh[side]]
      || (IS_SQ(opp_king) && ROW(opp_king) == eighth[side]))) {
        v.mgMob[side] += 5;
        v.egMob[side] += 10;
    }

    if ((side == WHITE && ROW(sq) > ROW_2) || (side == BLACK && ROW(sq) < ROW_7)) {
        if (isPiece(side, KNIGHT, rel_sq(side, B1))) v.positionalThemes[side] -= 2;
        if (isPiece(side, BISHOP, rel_sq(side, C1))) v.positionalThemes[side] -= 2;
        if (isPiece(side, BISHOP, rel_sq(side, F1))) v.positionalThemes[side] -= 2;
        if (isPiece(side, KNIGHT, rel_sq(side, G1))) v.positionalThemes[side] -= 2;
    }

    for (int dir = 0; dir < vectors[QUEEN]; ++dir) {
        for (int pos = sq;;) {
            pos += vector[QUEEN][dir];
            if (!IS_SQ(pos)) break;

            if (b.pieces[pos] == PIECE_EMPTY) {
                ++mob;
                if (IS_SQ(opp_king) && e.sqNearK[opp][opp_king][pos]) ++att;
            } else {
                if (b.color[pos] != side) {
                    ++mob;
                    if (IS_SQ(opp_king) && e.sqNearK[opp][opp_king][pos]) ++att;
                }
                break;
            }
        }
    }

    v.mgMob[side] += 1 * (mob - 14);
    v.egMob[side] += 2 * (mob - 14);

    if (att) {
        v.attCnt[side]++;
        v.attWeight[side] += 4 * att;
    }

    if (IS_SQ(opp_king)) {
        const int tropism = getTropism(sq, opp_king);
        v.mgTropism[side] += 2 * tropism;
        v.egTropism[side] += 4 * tropism;
    }
}

int wKingShield() noexcept {
    int result = 0;
    if (!IS_SQ(b.king_loc[WHITE])) return 0;

    if (COL(b.king_loc[WHITE]) > COL_E) {
        if (isPiece(WHITE, PAWN, F2))      result += e.SHIELD_2;
        else if (isPiece(WHITE, PAWN, F3)) result += e.SHIELD_3;

        if (isPiece(WHITE, PAWN, G2))      result += e.SHIELD_2;
        else if (isPiece(WHITE, PAWN, G3)) result += e.SHIELD_3;

        if (isPiece(WHITE, PAWN, H2))      result += e.SHIELD_2;
        else if (isPiece(WHITE, PAWN, H3)) result += e.SHIELD_3;
    } else if (COL(b.king_loc[WHITE]) < COL_D) {
        if (isPiece(WHITE, PAWN, A2))      result += e.SHIELD_2;
        else if (isPiece(WHITE, PAWN, A3)) result += e.SHIELD_3;

        if (isPiece(WHITE, PAWN, B2))      result += e.SHIELD_2;
        else if (isPiece(WHITE, PAWN, B3)) result += e.SHIELD_3;

        if (isPiece(WHITE, PAWN, C2))      result += e.SHIELD_2;
        else if (isPiece(WHITE, PAWN, C3)) result += e.SHIELD_3;
    }

    return result;
}

int bKingShield() noexcept {
    int result = 0;
    if (!IS_SQ(b.king_loc[BLACK])) return 0;

    if (COL(b.king_loc[BLACK]) > COL_E) {
        if (isPiece(BLACK, PAWN, F7))      result += e.SHIELD_2;
        else if (isPiece(BLACK, PAWN, F6)) result += e.SHIELD_3;

        if (isPiece(BLACK, PAWN, G7))      result += e.SHIELD_2;
        else if (isPiece(BLACK, PAWN, G6)) result += e.SHIELD_3;

        if (isPiece(BLACK, PAWN, H7))      result += e.SHIELD_2;
        else if (isPiece(BLACK, PAWN, H6)) result += e.SHIELD_3;
    } else if (COL(b.king_loc[BLACK]) < COL_D) {
        if (isPiece(BLACK, PAWN, A7))      result += e.SHIELD_2;
        else if (isPiece(BLACK, PAWN, A6)) result += e.SHIELD_3;

        if (isPiece(BLACK, PAWN, B7))      result += e.SHIELD_2;
        else if (isPiece(BLACK, PAWN, B6)) result += e.SHIELD_3;

        if (isPiece(BLACK, PAWN, C7))      result += e.SHIELD_2;
        else if (isPiece(BLACK, PAWN, C6)) result += e.SHIELD_3;
    }

    return result;
}

void blockedPieces(U8 side) noexcept {
    const U8 oppo = static_cast<U8>(side ^ 1);

    // central pawn blocked, bishop hard to develop
    if (isPiece(side, BISHOP, rel_sq(side, C1))
     && isPiece(side, PAWN,   rel_sq(side, D2))
     && b.color[rel_sq(side, D3)] != COLOR_EMPTY) {
        v.blockages[side] -= e.P_BLOCK_CENTRAL_PAWN;
    }

    if (isPiece(side, BISHOP, rel_sq(side, F1))
     && isPiece(side, PAWN,   rel_sq(side, E2))
     && b.color[rel_sq(side, E3)] != COLOR_EMPTY) {
        v.blockages[side] -= e.P_BLOCK_CENTRAL_PAWN;
    }

    // trapped knight
    if (isPiece(side, KNIGHT, rel_sq(side, A8))
     && (isPiece(oppo, PAWN, rel_sq(side, A7)) || isPiece(oppo, PAWN, rel_sq(side, C7)))) {
        v.blockages[side] -= e.P_KNIGHT_TRAPPED_A8;
    }

    if (isPiece(side, KNIGHT, rel_sq(side, H8))
     && (isPiece(oppo, PAWN, rel_sq(side, H7)) || isPiece(oppo, PAWN, rel_sq(side, F7)))) {
        v.blockages[side] -= e.P_KNIGHT_TRAPPED_A8;
    }

    if (isPiece(side, KNIGHT, rel_sq(side, A7))
     && isPiece(oppo, PAWN, rel_sq(side, A6))
     && isPiece(oppo, PAWN, rel_sq(side, B7))) {
        v.blockages[side] -= e.P_KNIGHT_TRAPPED_A7;
    }

    if (isPiece(side, KNIGHT, rel_sq(side, H7))
     && isPiece(oppo, PAWN, rel_sq(side, H6))
     && isPiece(oppo, PAWN, rel_sq(side, G7))) {
        v.blockages[side] -= e.P_KNIGHT_TRAPPED_A7;
    }

    // knight blocking queenside pawns
    if (isPiece(side, KNIGHT, rel_sq(side, C3))
     && isPiece(side, PAWN,   rel_sq(side, C2))
     && isPiece(side, PAWN,   rel_sq(side, D4))
     && !isPiece(side, PAWN,  rel_sq(side, E4))) {
        v.blockages[side] -= e.P_C3_KNIGHT;
    }

    // trapped bishop
    if (isPiece(side, BISHOP, rel_sq(side, A7)) && isPiece(oppo, PAWN, rel_sq(side, B6))) {
        v.blockages[side] -= e.P_BISHOP_TRAPPED_A7;
    }
    if (isPiece(side, BISHOP, rel_sq(side, H7)) && isPiece(oppo, PAWN, rel_sq(side, G6))) {
        v.blockages[side] -= e.P_BISHOP_TRAPPED_A7;
    }
    if (isPiece(side, BISHOP, rel_sq(side, B8)) && isPiece(oppo, PAWN, rel_sq(side, C7))) {
        v.blockages[side] -= e.P_BISHOP_TRAPPED_A7;
    }
    if (isPiece(side, BISHOP, rel_sq(side, G8)) && isPiece(oppo, PAWN, rel_sq(side, F7))) {
        v.blockages[side] -= e.P_BISHOP_TRAPPED_A7;
    }
    if (isPiece(side, BISHOP, rel_sq(side, A6)) && isPiece(oppo, PAWN, rel_sq(side, B5))) {
        v.blockages[side] -= e.P_BISHOP_TRAPPED_A6;
    }
    if (isPiece(side, BISHOP, rel_sq(side, H6)) && isPiece(oppo, PAWN, rel_sq(side, G5))) {
        v.blockages[side] -= e.P_BISHOP_TRAPPED_A6;
    }

    // bishop on initial square supporting castled king
    if (isPiece(side, BISHOP, rel_sq(side, F1)) && isPiece(side, KING, rel_sq(side, G1))) {
        v.positionalThemes[side] += e.RETURNING_BISHOP;
    }
    if (isPiece(side, BISHOP, rel_sq(side, C1)) && isPiece(side, KING, rel_sq(side, B1))) {
        v.positionalThemes[side] += e.RETURNING_BISHOP;
    }

    // uncastled king blocking own rook
    if ((isPiece(side, KING, rel_sq(side, F1)) || isPiece(side, KING, rel_sq(side, G1)))
     && (isPiece(side, ROOK, rel_sq(side, H1)) || isPiece(side, ROOK, rel_sq(side, G1)))) {
        v.blockages[side] -= e.P_KING_BLOCKS_ROOK;
    }

    if ((isPiece(side, KING, rel_sq(side, C1)) || isPiece(side, KING, rel_sq(side, B1)))
     && (isPiece(side, ROOK, rel_sq(side, A1)) || isPiece(side, ROOK, rel_sq(side, B1)))) {
        v.blockages[side] -= e.P_KING_BLOCKS_ROOK;
    }
}

} // namespace

int eval([[maybe_unused]] int alpha, [[maybe_unused]] int beta, bool use_hash) {
    if (use_hash) {
        const int probeval = tteval_probe();
        if (probeval != INVALID) {
            return probeval;
        }
    }

    int result = 0;

    v = eval_vector{};
    v.gamePhase = b.piece_cnt[WHITE][KNIGHT] + b.piece_cnt[WHITE][BISHOP]
                + 2 * b.piece_cnt[WHITE][ROOK] + 4 * b.piece_cnt[WHITE][QUEEN]
                + b.piece_cnt[BLACK][KNIGHT] + b.piece_cnt[BLACK][BISHOP]
                + 2 * b.piece_cnt[BLACK][ROOK] + 4 * b.piece_cnt[BLACK][QUEEN];

    int mgScore = b.piece_material[WHITE] + b.pawn_material[WHITE] + b.pcsq_mg[WHITE]
                - b.piece_material[BLACK] - b.pawn_material[BLACK] - b.pcsq_mg[BLACK];
    int egScore = b.piece_material[WHITE] + b.pawn_material[WHITE] + b.pcsq_eg[WHITE]
                - b.piece_material[BLACK] - b.pawn_material[BLACK] - b.pcsq_eg[BLACK];

    v.kingShield[WHITE] = wKingShield();
    v.kingShield[BLACK] = bKingShield();
    blockedPieces(WHITE);
    blockedPieces(BLACK);
    mgScore += (v.kingShield[WHITE] - v.kingShield[BLACK]);

    /* tempo bonus */
    result += (b.stm == WHITE) ? e.TEMPO : -e.TEMPO;

    /* material adjustments */
    if (b.piece_cnt[WHITE][BISHOP] > 1) v.adjustMaterial[WHITE] += e.BISHOP_PAIR;
    if (b.piece_cnt[BLACK][BISHOP] > 1) v.adjustMaterial[BLACK] += e.BISHOP_PAIR;
    if (b.piece_cnt[WHITE][KNIGHT] > 1) v.adjustMaterial[WHITE] -= e.P_KNIGHT_PAIR;
    if (b.piece_cnt[BLACK][KNIGHT] > 1) v.adjustMaterial[BLACK] -= e.P_KNIGHT_PAIR;
    if (b.piece_cnt[WHITE][ROOK]   > 1) v.adjustMaterial[WHITE] -= e.P_ROOK_PAIR;
    if (b.piece_cnt[BLACK][ROOK]   > 1) v.adjustMaterial[BLACK] -= e.P_ROOK_PAIR;

    const int wpawns = std::min<int>(b.piece_cnt[WHITE][PAWN], 8);
    const int bpawns = std::min<int>(b.piece_cnt[BLACK][PAWN], 8);

    v.adjustMaterial[WHITE] += n_adj[wpawns] * b.piece_cnt[WHITE][KNIGHT];
    v.adjustMaterial[BLACK] += n_adj[bpawns] * b.piece_cnt[BLACK][KNIGHT];
    v.adjustMaterial[WHITE] += r_adj[wpawns] * b.piece_cnt[WHITE][ROOK];
    v.adjustMaterial[BLACK] += r_adj[bpawns] * b.piece_cnt[BLACK][ROOK];

    result += getPawnScore();

    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            const int sq = SET_SQ(row, col);
            if (b.color[sq] != COLOR_EMPTY) {
                switch (b.pieces[sq]) {
                case KNIGHT: EvalKnight(sq, b.color[sq]); break;
                case BISHOP: EvalBishop(sq, b.color[sq]); break;
                case ROOK:   EvalRook(sq, b.color[sq]);   break;
                case QUEEN:  EvalQueen(sq, b.color[sq]);  break;
                default:     break;
                }
            }
        }
    }

    mgScore += (v.mgMob[WHITE] - v.mgMob[BLACK]);
    egScore += (v.egMob[WHITE] - v.egMob[BLACK]);
    mgScore += (v.mgTropism[WHITE] - v.mgTropism[BLACK]);
    egScore += (v.egTropism[WHITE] - v.egTropism[BLACK]);

    const int mgWeight = std::min(v.gamePhase, 24);
    const int egWeight = 24 - mgWeight;
    result += ((mgScore * mgWeight) + (egScore * egWeight)) / 24;

    result += (v.blockages[WHITE] - v.blockages[BLACK]);
    result += (v.positionalThemes[WHITE] - v.positionalThemes[BLACK]);
    result += (v.adjustMaterial[WHITE] - v.adjustMaterial[BLACK]);

    if (v.attCnt[WHITE] < 2 || b.piece_cnt[WHITE][QUEEN] == 0) v.attWeight[WHITE] = 0;
    if (v.attCnt[BLACK] < 2 || b.piece_cnt[BLACK][QUEEN] == 0) v.attWeight[BLACK] = 0;
    result += SafetyTable[std::clamp(v.attWeight[WHITE], 0, 99)];
    result -= SafetyTable[std::clamp(v.attWeight[BLACK], 0, 99)];

    /* Low material correction */
    const int stronger = (result > 0) ? WHITE : BLACK;
    const int weaker   = stronger ^ 1;

    if (b.pawn_material[stronger] == 0) {
        if (b.piece_material[stronger] < 400) return 0;

        if (b.pawn_material[weaker] == 0
         && b.piece_material[stronger] == 2 * e.PIECE_VALUE[KNIGHT]) {
            return 0;
        }

        if (b.piece_material[stronger] == e.PIECE_VALUE[ROOK]
         && b.piece_material[weaker] == e.PIECE_VALUE[BISHOP]) {
            result /= 2;
        }
        if (b.piece_material[stronger] == e.PIECE_VALUE[ROOK]
         && b.piece_material[weaker] == e.PIECE_VALUE[KNIGHT]) {
            result /= 2;
        }
        if (b.piece_material[stronger] == e.PIECE_VALUE[ROOK] + e.PIECE_VALUE[BISHOP]
         && b.piece_material[weaker] == e.PIECE_VALUE[ROOK]) {
            result /= 2;
        }
        if (b.piece_material[stronger] == e.PIECE_VALUE[ROOK] + e.PIECE_VALUE[KNIGHT]
         && b.piece_material[weaker] == e.PIECE_VALUE[ROOK]) {
            result /= 2;
        }
    }

    if (b.stm == BLACK) result = -result;

    tteval_save(result);
    return result;
}

bool isPiece(U8 color, U8 piece, int sq) noexcept {
    assert(IS_SQ(sq));
    return b.pieces[sq] == piece && b.color[sq] == color;
}

void printEval() {
    std::printf("------------------------------------------\n");
    std::printf("Total value (for side to move): %d \n", eval(-INF, INF, false));
    std::printf("Material balance       : %d \n",
                b.piece_material[WHITE] + b.pawn_material[WHITE]
                - b.piece_material[BLACK] - b.pawn_material[BLACK]);
    std::printf("Material adjustment    : ");
    printEvalFactor(v.adjustMaterial[WHITE], v.adjustMaterial[BLACK]);
    std::printf("Mg Piece/square tables : ");
    printEvalFactor(b.pcsq_mg[WHITE], b.pcsq_mg[BLACK]);
    std::printf("Eg Piece/square tables : ");
    printEvalFactor(b.pcsq_eg[WHITE], b.pcsq_eg[BLACK]);
    std::printf("Mg Mobility            : ");
    printEvalFactor(v.mgMob[WHITE], v.mgMob[BLACK]);
    std::printf("Eg Mobility            : ");
    printEvalFactor(v.egMob[WHITE], v.egMob[BLACK]);
    std::printf("Mg Tropism             : ");
    printEvalFactor(v.mgTropism[WHITE], v.mgTropism[BLACK]);
    std::printf("Eg Tropism             : ");
    printEvalFactor(v.egTropism[WHITE], v.egTropism[BLACK]);
    std::printf("Pawn structure         : %d \n", evalPawnStructure());
    std::printf("Blockages              : ");
    printEvalFactor(v.blockages[WHITE], v.blockages[BLACK]);
    std::printf("Positional themes      : ");
    printEvalFactor(v.positionalThemes[WHITE], v.positionalThemes[BLACK]);
    std::printf("King Shield            : ");
    printEvalFactor(v.kingShield[WHITE], v.kingShield[BLACK]);
    std::printf("Tempo                  : %d\n", (b.stm == WHITE) ? e.TEMPO : -e.TEMPO);
    std::printf("------------------------------------------\n");
    std::fflush(stdout);
}

void printEvalFactor(int wh, int bl) {
    std::printf("white %4d, black %4d, total: %4d \n", wh, bl, wh - bl);
}

int getTropism(int sq1, int sq2) noexcept {
    return 7 - (std::abs(ROW(sq1) - ROW(sq2)) + std::abs(COL(sq1) - COL(sq2)));
}
