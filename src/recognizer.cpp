#include "recognizer.h"
#include "0x88_math.h"
#include "types.h"

namespace {

[[nodiscard]] constexpr bool is_rim_sq(int sq) noexcept {
    return ROW(sq) == ROW_1 || ROW(sq) == ROW_8
        || COL(sq) == COL_A || COL(sq) == COL_H;
}

} // namespace

/* Assumes the position is legal, i.e. side to move is not in check. */
bool isDraw() noexcept {
    /* no pawns */
    if (!b.pawn_material[WHITE] && !b.pawn_material[BLACK]) {
        /* Both sides have at most one minor piece; avoid claiming an immediate
           draw if a lone king stands on the rim (help-mate corner guard). */
        if (b.piece_material[WHITE] < 400
         && b.piece_material[BLACK] < 400
         && (!is_rim_sq(b.king_loc[WHITE]) || b.piece_material[BLACK] == 0)
         && (!is_rim_sq(b.king_loc[BLACK]) || b.piece_material[WHITE] == 0)) {
            return true;
        }
    }

    return false;
}
