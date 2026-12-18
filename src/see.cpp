#include "see.h"
#include "attacks.h"
#include "board.h"

/******************************************************************************
 * Approximation proposed by Harm Geert Mueller under the acronym BLIND
 * (Better, or Lower If Not Defended). Detects obviously good captures for
 * move ordering.
 ******************************************************************************/

int Blind(smove move) {
    const int sq_to = move.to;
    const int sq_fr = move.from;
    const U8  pc_fr = b.pieces[sq_fr];
    const U8  pc_to = b.pieces[sq_to];

    /* captures by pawn do not lose material */
    if (pc_fr == PAWN) return 1;

    /* captures "lower takes higher" (as well as BxN) are good by definition */
    if (e.SORT_VALUE[pc_to] >= e.SORT_VALUE[pc_fr] - 50) {
        return 1;
    }

    /* remove attacker so X-ray defenders show up */
    clearSq(sq_fr);

    const bool undefended = !isAttacked(static_cast<U8>(b.stm ^ 1), sq_to);
    fillSq(b.stm, pc_fr, sq_fr);

    return undefended ? 1 : 0;
}
