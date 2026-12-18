#include "movegen.h"
#include "0x88_math.h"
#include "attacks.h"
#include "see.h"

#include <utility>

const bool slide[5] = {false, true, true, true, false};
const int  vectors[5] = {8, 8, 4, 4, 8};
const S8   vector[5][8] = {
    {SW, SOUTH, SE, WEST, EAST, NW, NORTH, NE},
    {SW, SOUTH, SE, WEST, EAST, NW, NORTH, NE},
    {SOUTH, WEST, EAST, NORTH, 0, 0, 0, 0},
    {SW, SE, NW, NE, 0, 0, 0, 0},
    {-33, -31, -18, -14, 14, 18, 31, 33}
};

namespace {

void movegen_push(smove* m, U8& movecount, int from, int to, U8 piece_from, U8 piece_cap, U8 flags) {
    assert(IS_SQ(from) && IS_SQ(to));
    if (movecount >= MAX_MOVES - 4) {
        return;
    }

    smove& mv = m[movecount];
    mv.from       = static_cast<U8>(from);
    mv.to         = static_cast<U8>(to);
    mv.piece_from = piece_from;
    mv.piece_to   = piece_from;
    mv.piece_cap  = piece_cap;
    mv.flags      = flags;
    mv.ply        = b.ply;
    mv.castle     = b.castle;
    mv.ep         = b.ep;
    mv.id         = movecount;

    /* Quiet moves are sorted by history score. */
    mv.score = sd.history[b.stm][from][to];

    /* Capture scoring via MVV/LVA + Blind() */
    if (piece_cap != PIECE_EMPTY) {
        if (Blind(mv) == 0) {
            mv.score = e.SORT_VALUE[piece_cap] + piece_from;
        } else {
            mv.score = SORT_CAPT + e.SORT_VALUE[piece_cap] + piece_from;
        }
    }

    if (piece_from == PAWN && to == b.ep) {
        mv.score = SORT_CAPT + e.SORT_VALUE[PAWN] + 5;
        mv.flags = MFLAG_EPCAPTURE;
    }

    /* Generate all four promotions */
    if (piece_from == PAWN && (ROW(to) == ROW_1 || ROW(to) == ROW_8)) {
        mv.flags |= MFLAG_PROMOTION;
        const smove base = mv;
        const U8 base_idx = movecount;

        for (U8 prompiece = QUEEN; prompiece <= KNIGHT; ++prompiece) {
            const U8 idx = static_cast<U8>(base_idx + prompiece - 1);
            m[idx] = base;
            m[idx].piece_to = prompiece;
            m[idx].score += SORT_PROM + e.SORT_VALUE[prompiece];
            m[idx].id = idx;
        }
        movecount = static_cast<U8>(movecount + 3);
    }

    ++movecount;
}

void movegen_pawn_move(smove* m, U8& movecount, int sq, bool promotion_only) {
    if (b.stm == WHITE) {
        if (promotion_only && ROW(sq) != ROW_7) return;

        if (IS_SQ(sq + NORTH) && b.pieces[sq + NORTH] == PIECE_EMPTY) {
            movegen_push(m, movecount, sq, sq + NORTH, PAWN, PIECE_EMPTY, MFLAG_NORMAL);

            if (ROW(sq) == ROW_2 && b.pieces[sq + NN] == PIECE_EMPTY) {
                movegen_push(m, movecount, sq, sq + NN, PAWN, PIECE_EMPTY, MFLAG_EP);
            }
        }
    } else {
        if (promotion_only && ROW(sq) != ROW_2) return;

        if (IS_SQ(sq + SOUTH) && b.pieces[sq + SOUTH] == PIECE_EMPTY) {
            movegen_push(m, movecount, sq, sq + SOUTH, PAWN, PIECE_EMPTY, MFLAG_NORMAL);

            if (ROW(sq) == ROW_7 && b.pieces[sq + SS] == PIECE_EMPTY) {
                movegen_push(m, movecount, sq, sq + SS, PAWN, PIECE_EMPTY, MFLAG_EP);
            }
        }
    }
}

void movegen_pawn_capt(smove* m, U8& movecount, int sq) {
    const U8 opp = static_cast<U8>(b.stm ^ 1);
    if (b.stm == WHITE) {
        if (IS_SQ(sq + NW) && (b.ep == sq + NW || b.color[sq + NW] == opp)) {
            movegen_push(m, movecount, sq, sq + NW, PAWN, b.pieces[sq + NW], MFLAG_CAPTURE);
        }
        if (IS_SQ(sq + NE) && (b.ep == sq + NE || b.color[sq + NE] == opp)) {
            movegen_push(m, movecount, sq, sq + NE, PAWN, b.pieces[sq + NE], MFLAG_CAPTURE);
        }
    } else {
        if (IS_SQ(sq + SE) && (b.ep == sq + SE || b.color[sq + SE] == opp)) {
            movegen_push(m, movecount, sq, sq + SE, PAWN, b.pieces[sq + SE], MFLAG_CAPTURE);
        }
        if (IS_SQ(sq + SW) && (b.ep == sq + SW || b.color[sq + SW] == opp)) {
            movegen_push(m, movecount, sq, sq + SW, PAWN, b.pieces[sq + SW], MFLAG_CAPTURE);
        }
    }
}

} // namespace

U8 movegen(smove* moves, U8 tt_move) {
    U8 movecount = 0;
    const U8 opp = static_cast<U8>(b.stm ^ 1);

    // Castling
    if (b.stm == WHITE) {
        if (b.castle & CASTLE_WK) {
            if (b.pieces[F1] == PIECE_EMPTY
             && b.pieces[G1] == PIECE_EMPTY
             && !isAttacked(opp, E1)
             && !isAttacked(opp, F1)
             && !isAttacked(opp, G1)) {
                movegen_push(moves, movecount, E1, G1, KING, PIECE_EMPTY, MFLAG_CASTLE);
            }
        }
        if (b.castle & CASTLE_WQ) {
            if (b.pieces[B1] == PIECE_EMPTY
             && b.pieces[C1] == PIECE_EMPTY
             && b.pieces[D1] == PIECE_EMPTY
             && !isAttacked(opp, E1)
             && !isAttacked(opp, D1)
             && !isAttacked(opp, C1)) {
                movegen_push(moves, movecount, E1, C1, KING, PIECE_EMPTY, MFLAG_CASTLE);
            }
        }
    } else {
        if (b.castle & CASTLE_BK) {
            if (b.pieces[F8] == PIECE_EMPTY
             && b.pieces[G8] == PIECE_EMPTY
             && !isAttacked(opp, E8)
             && !isAttacked(opp, F8)
             && !isAttacked(opp, G8)) {
                movegen_push(moves, movecount, E8, G8, KING, PIECE_EMPTY, MFLAG_CASTLE);
            }
        }
        if (b.castle & CASTLE_BQ) {
            if (b.pieces[B8] == PIECE_EMPTY
             && b.pieces[C8] == PIECE_EMPTY
             && b.pieces[D8] == PIECE_EMPTY
             && !isAttacked(opp, E8)
             && !isAttacked(opp, D8)
             && !isAttacked(opp, C8)) {
                movegen_push(moves, movecount, E8, C8, KING, PIECE_EMPTY, MFLAG_CASTLE);
            }
        }
    }

    for (int sq = 0; sq < 120; ++sq) {
        if (!IS_SQ(sq)) continue;

        if (b.color[sq] == b.stm) {
            const U8 pc = b.pieces[sq];
            if (pc == PAWN) {
                movegen_pawn_move(moves, movecount, sq, false);
                movegen_pawn_capt(moves, movecount, sq);
            } else {
                assert(pc < 5);
                for (int dir = 0; dir < vectors[pc]; ++dir) {
                    for (int pos = sq;;) {
                        pos += vector[pc][dir];
                        if (!IS_SQ(pos)) break;

                        if (b.pieces[pos] == PIECE_EMPTY) {
                            movegen_push(moves, movecount, sq, pos, pc, PIECE_EMPTY, MFLAG_NORMAL);
                        } else {
                            if (b.color[pos] != b.stm) {
                                movegen_push(moves, movecount, sq, pos, pc, b.pieces[pos], MFLAG_CAPTURE);
                            }
                            break;
                        }

                        if (!slide[pc]) break;
                    }
                }
            }
        }
    }

    if (tt_move != NO_TT_MOVE && tt_move < movecount) {
        moves[tt_move].score = SORT_HASH;
    }

    return movecount;
}

U8 movegen_qs(smove* moves) {
    U8 movecount = 0;

    for (int sq = 0; sq < 120; ++sq) {
        if (!IS_SQ(sq)) continue;

        if (b.color[sq] == b.stm) {
            const U8 pc = b.pieces[sq];
            if (pc == PAWN) {
                movegen_pawn_move(moves, movecount, sq, true);
                movegen_pawn_capt(moves, movecount, sq);
            } else {
                assert(pc < 5);
                for (int dir = 0; dir < vectors[pc]; ++dir) {
                    for (int pos = sq;;) {
                        pos += vector[pc][dir];
                        if (!IS_SQ(pos)) break;

                        if (b.pieces[pos] != PIECE_EMPTY) {
                            if (b.color[pos] != b.stm) {
                                movegen_push(moves, movecount, sq, pos, pc, b.pieces[pos], MFLAG_CAPTURE);
                            }
                            break;
                        }

                        if (!slide[pc]) break;
                    }
                }
            }
        }
    }

    return movecount;
}

void movegen_sort(U8 movecount, smove* m, U8 current) {
    int high = current;

    for (int i = current + 1; i < movecount; ++i) {
        if (m[i].score > m[high].score) {
            high = i;
        }
    }

    std::swap(m[high], m[current]);
}
