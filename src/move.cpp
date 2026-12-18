#include "move.h"
#include "0x88_math.h"
#include "attacks.h"
#include "board.h"
#include "movegen.h"
#include "transposition.h"

#include <cstdlib>

int move_makeNull() {
    b.stm ^= 1;
    b.hash ^= zobrist.color;
    b.ply++;
    if (b.ep != NO_SQ) {
        b.hash ^= zobrist.ep[b.ep];
        b.ep = NO_SQ;
    }
    return 0;
}

int move_unmakeNull(S8 ep) {
    b.stm ^= 1;
    b.hash ^= zobrist.color;
    b.ply--;
    if (ep != NO_SQ) {
        b.hash ^= zobrist.ep[ep];
        b.ep = ep;
    }
    return 0;
}

int move_make(smove move) {
    /* switch the side to move */
    b.stm ^= 1;
    b.hash ^= zobrist.color;

    /* a capture or a pawn move clears b.ply */
    b.ply++;
    if (move.piece_from == PAWN || move_iscapt(move)) {
        b.ply = 0;
    }

    /* in case of a capture, clear the destination square first */
    if (b.pieces[move.to] != PIECE_EMPTY) {
        clearSq(move.to);
    }

    /* vacate source square and place piece on destination square */
    clearSq(move.from);
    fillSq(static_cast<U8>(b.stm ^ 1), move.piece_to, move.to);

    /* update castling rights */
    const U8 old_castle = b.castle;
    switch (move.from) {
    case H1: b.castle &= static_cast<U8>(~CASTLE_WK); break;
    case E1: b.castle &= static_cast<U8>(~(CASTLE_WK | CASTLE_WQ)); break;
    case A1: b.castle &= static_cast<U8>(~CASTLE_WQ); break;
    case H8: b.castle &= static_cast<U8>(~CASTLE_BK); break;
    case E8: b.castle &= static_cast<U8>(~(CASTLE_BK | CASTLE_BQ)); break;
    case A8: b.castle &= static_cast<U8>(~CASTLE_BQ); break;
    default: break;
    }
    switch (move.to) {
    case H1: b.castle &= static_cast<U8>(~CASTLE_WK); break;
    case E1: b.castle &= static_cast<U8>(~(CASTLE_WK | CASTLE_WQ)); break;
    case A1: b.castle &= static_cast<U8>(~CASTLE_WQ); break;
    case H8: b.castle &= static_cast<U8>(~CASTLE_BK); break;
    case E8: b.castle &= static_cast<U8>(~(CASTLE_BK | CASTLE_BQ)); break;
    case A8: b.castle &= static_cast<U8>(~CASTLE_BQ); break;
    default: break;
    }
    b.hash ^= zobrist.castling[old_castle];
    b.hash ^= zobrist.castling[b.castle];

    /* complete castling rook move */
    if (move.flags & MFLAG_CASTLE) {
        if (move.to == G1) {
            clearSq(H1);
            fillSq(WHITE, ROOK, F1);
        } else if (move.to == C1) {
            clearSq(A1);
            fillSq(WHITE, ROOK, D1);
        } else if (move.to == G8) {
            clearSq(H8);
            fillSq(BLACK, ROOK, F8);
        } else if (move.to == C8) {
            clearSq(A8);
            fillSq(BLACK, ROOK, D8);
        }
    }

    /* update en passant state */
    if (b.ep != NO_SQ) {
        b.hash ^= zobrist.ep[b.ep];
        b.ep = NO_SQ;
    }
    const int diff = std::abs(static_cast<int>(move.from) - static_cast<int>(move.to));
    const int ep_sq = (static_cast<int>(move.from) + static_cast<int>(move.to)) / 2;
    if (move.piece_from == PAWN && diff == 32 && b.pawn_ctrl[b.stm][ep_sq]) {
        b.ep = static_cast<S8>(ep_sq);
        b.hash ^= zobrist.ep[b.ep];
    }

    /* remove pawn captured en passant */
    if (move.flags & MFLAG_EPCAPTURE) {
        if ((b.stm ^ 1) == WHITE) {
            clearSq(static_cast<int>(move.to) - 16);
        } else {
            clearSq(static_cast<int>(move.to) + 16);
        }
    }

    ++b.rep_index;
    if (b.rep_index >= 0 && b.rep_index < REP_STACK_SIZE) {
        b.rep_stack[b.rep_index] = b.hash;
    }

    return 0;
}

int move_unmake(smove move) {
    b.stm ^= 1;
    b.hash ^= zobrist.color;

    b.ply = move.ply;

    /* restore en passant square */
    if (b.ep != NO_SQ) {
        b.hash ^= zobrist.ep[b.ep];
    }
    if (move.ep != NO_SQ) {
        b.hash ^= zobrist.ep[move.ep];
    }
    b.ep = move.ep;

    /* move the piece back */
    clearSq(move.to);
    fillSq(b.stm, move.piece_from, move.from);

    /* restore captured piece */
    if (move_iscapt(move)) {
        fillSq(static_cast<U8>(b.stm ^ 1), move.piece_cap, move.to);
    }

    /* un-castle rook */
    if (move.flags & MFLAG_CASTLE) {
        if (move.to == G1) {
            clearSq(F1);
            fillSq(WHITE, ROOK, H1);
        } else if (move.to == C1) {
            clearSq(D1);
            fillSq(WHITE, ROOK, A1);
        } else if (move.to == G8) {
            clearSq(F8);
            fillSq(BLACK, ROOK, H8);
        } else if (move.to == C8) {
            clearSq(D8);
            fillSq(BLACK, ROOK, A8);
        }
    }

    /* restore castling flags */
    b.hash ^= zobrist.castling[move.castle];
    b.hash ^= zobrist.castling[b.castle];
    b.castle = move.castle;

    /* restore pawn captured en passant */
    if (move.flags & MFLAG_EPCAPTURE) {
        if (b.stm == WHITE) {
            fillSq(BLACK, PAWN, static_cast<int>(move.to) - 16);
        } else {
            fillSq(WHITE, PAWN, static_cast<int>(move.to) + 16);
        }
    }

    --b.rep_index;
    return 0;
}

bool move_iscapt(smove m) noexcept {
    return m.piece_cap != PIECE_EMPTY;
}

bool move_isprom(smove m) noexcept {
    return m.piece_from != m.piece_to;
}

bool move_canSimplify(smove m) noexcept {
    if (m.piece_cap == PAWN
     || m.piece_cap == PIECE_EMPTY
     || b.piece_material[b.stm ^ 1] - e.PIECE_VALUE[m.piece_cap] > e.ENDGAME_MAT) {
        return false;
    }
    return true;
}

int move_countLegal() {
    smove mlist[MAX_MOVES];
    const int mcount = movegen(mlist, NO_TT_MOVE);
    int result = 0;

    for (int i = 0; i < mcount; ++i) {
        move_make(mlist[i]);
        if (!isAttacked(b.stm, b.king_loc[b.stm ^ 1])) {
            ++result;
        }
        move_unmake(mlist[i]);
    }

    return result;
}

bool move_isLegal(smove m) {
    smove movelist[MAX_MOVES];
    const int movecount = movegen(movelist, NO_TT_MOVE);

    for (int i = 0; i < movecount; ++i) {
        if (movelist[i].from == m.from
         && movelist[i].to == m.to
         && movelist[i].piece_to == m.piece_to) {
            move_make(movelist[i]);
            const bool legal = !isAttacked(b.stm, b.king_loc[b.stm ^ 1]);
            move_unmake(movelist[i]);
            return legal;
        }
    }

    return false;
}
