#include "quiescence.h"
#include "0x88_math.h"
#include "attacks.h"
#include "eval.h"
#include "move.h"
#include "movegen.h"
#include "search.h"

int Quiesce(int alpha, int beta) {
    CheckInput();
    if (time_over) return 0;

    sd.nodes++;
    sd.q_nodes++;

    /* stand-pat score */
    int val = eval(alpha, beta, true);
    const int stand_pat = val;

    if (val >= beta) {
        return beta;
    }

    if (alpha < val) {
        alpha = val;
    }

    if (b.rep_index >= REP_STACK_SIZE - 2) {
        return alpha;
    }

    smove movelist[MAX_MOVES];
    const U8 mcount = movegen_qs(movelist);

    for (U8 i = 0; i < mcount; ++i) {
        movegen_sort(mcount, movelist, i);

        if (movelist[i].piece_cap == KING) return INF;

        /* Delta cutoff */
        if (movelist[i].piece_cap != PIECE_EMPTY
         && stand_pat + e.PIECE_VALUE[movelist[i].piece_cap] + 200 < alpha
         && b.piece_material[b.stm ^ 1] - e.PIECE_VALUE[movelist[i].piece_cap] > e.ENDGAME_MAT
         && !move_isprom(movelist[i])) {
            continue;
        }

        /* Bad-capture heuristic */
        if (badCapture(movelist[i])
         && !move_canSimplify(movelist[i])
         && !move_isprom(movelist[i])) {
            continue;
        }

        move_make(movelist[i]);
        val = -Quiesce(-beta, -alpha);
        move_unmake(movelist[i]);

        if (time_over) return 0;

        if (val > alpha) {
            if (val >= beta) return beta;
            alpha = val;
        }
    }

    return alpha;
}

bool badCapture(smove move) {
    if (move.piece_from == PAWN || move.piece_cap == PIECE_EMPTY) {
        return false;
    }

    /* "lower takes higher" (as well as BxN) are good by definition */
    if (e.PIECE_VALUE[move.piece_cap] >= e.PIECE_VALUE[move.piece_from] - 50) {
        return false;
    }

    const U8 opp = static_cast<U8>(b.color[move.from] ^ 1);

    if (b.pawn_ctrl[opp][move.to]
     && e.PIECE_VALUE[move.piece_cap] + 200 < e.PIECE_VALUE[move.piece_from]) {
        return true;
    }

    if (e.PIECE_VALUE[move.piece_cap] + 500 < e.PIECE_VALUE[move.piece_from]) {
        if (leaperAttack(opp, move.to, KNIGHT)) return true;
        if (bishAttack(opp, move.to, NE)) return true;
        if (bishAttack(opp, move.to, NW)) return true;
        if (bishAttack(opp, move.to, SE)) return true;
        if (bishAttack(opp, move.to, SW)) return true;
    }

    return false;
}
