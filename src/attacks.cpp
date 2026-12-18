#include "attacks.h"
#include "0x88_math.h"
#include "eval.h"

bool isAttacked(U8 byColor, int sq) {
    assert(IS_SQ(sq));
    assert(byColor < 2);

    /* pawns */
    if (b.pawn_ctrl[byColor][sq]) {
        return true;
    }

    /* knights */
    if (leaperAttack(byColor, sq, KNIGHT)) {
        return true;
    }

    /* kings */
    if (leaperAttack(byColor, sq, KING)) {
        return true;
    }

    /* straight line sliders */
    if (straightAttack(byColor, sq, NORTH)
     || straightAttack(byColor, sq, SOUTH)
     || straightAttack(byColor, sq, EAST)
     || straightAttack(byColor, sq, WEST)) {
        return true;
    }

    /* diagonal sliders */
    if (diagAttack(byColor, sq, NE)
     || diagAttack(byColor, sq, SE)
     || diagAttack(byColor, sq, NW)
     || diagAttack(byColor, sq, SW)) {
        return true;
    }

    return false;
}

bool leaperAttack(U8 byColor, int sq, U8 byPiece) {
    for (int dir = 0; dir < 8; ++dir) {
        const int nextSq = sq + vector[byPiece][dir];
        if (IS_SQ(nextSq) && isPiece(byColor, byPiece, nextSq)) {
            return true;
        }
    }
    return false;
}

bool straightAttack(U8 byColor, int sq, int vect) {
    int nextSq = sq + vect;

    while (IS_SQ(nextSq)) {
        if (b.color[nextSq] != COLOR_EMPTY) {
            return b.color[nextSq] == byColor
                && (b.pieces[nextSq] == ROOK || b.pieces[nextSq] == QUEEN);
        }
        nextSq += vect;
    }
    return false;
}

bool diagAttack(U8 byColor, int sq, int vect) {
    int nextSq = sq + vect;

    while (IS_SQ(nextSq)) {
        if (b.color[nextSq] != COLOR_EMPTY) {
            return b.color[nextSq] == byColor
                && (b.pieces[nextSq] == BISHOP || b.pieces[nextSq] == QUEEN);
        }
        nextSq += vect;
    }
    return false;
}

bool bishAttack(U8 byColor, int sq, int vect) {
    int nextSq = sq + vect;

    while (IS_SQ(nextSq)) {
        if (b.color[nextSq] != COLOR_EMPTY) {
            return b.color[nextSq] == byColor
                && b.pieces[nextSq] == BISHOP;
        }
        nextSq += vect;
    }
    return false;
}
