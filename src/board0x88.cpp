#include "board.h"
#include "0x88_math.h"
#include "search.h"
#include "transposition.h"
#include "util.h"

#include <charconv>
#include <cstdio>
#include <string_view>

sboard b;

void clearBoard() {
    for (int sq = 0; sq < 128; ++sq) {
        b.pieces[sq] = PIECE_EMPTY;
        b.color[sq]  = COLOR_EMPTY;
        b.pawn_ctrl[WHITE][sq] = 0;
        b.pawn_ctrl[BLACK][sq] = 0;
    }

    b.castle    = 0;
    b.ep        = NO_SQ;
    b.ply       = 0;
    b.hash      = 0;
    b.phash     = 0;
    b.stm       = WHITE;
    b.rep_index = 0;

    b.king_loc[WHITE] = NO_SQ;
    b.king_loc[BLACK] = NO_SQ;

    b.piece_material[WHITE] = 0;
    b.piece_material[BLACK] = 0;
    b.pawn_material[WHITE]  = 0;
    b.pawn_material[BLACK]  = 0;
    b.pcsq_mg[WHITE] = 0;
    b.pcsq_mg[BLACK] = 0;
    b.pcsq_eg[WHITE] = 0;
    b.pcsq_eg[BLACK] = 0;

    for (int i = 0; i < 6; ++i) {
        b.piece_cnt[WHITE][i] = 0;
        b.piece_cnt[BLACK][i] = 0;
    }

    for (int i = 0; i < 8; ++i) {
        b.pawns_on_file[WHITE][i] = 0;
        b.pawns_on_file[BLACK][i] = 0;
        b.pawns_on_rank[WHITE][i] = 0;
        b.pawns_on_rank[BLACK][i] = 0;
    }
}

/******************************************************************************
 * fillSq() and clearSq(), beside placing a piece on a given square or erasing
 * it, must take care for all the incrementally updated stuff: hash keys,
 * piece counters, material and pcsq values, pawn-related data, king location.
 ******************************************************************************/

void fillSq(U8 color, U8 piece, int sq) {
    assert(IS_SQ(sq));
    assert(color < 2);
    assert(piece < 6);

    b.pieces[sq] = piece;
    b.color[sq]  = color;

    if (piece == KING) {
        b.king_loc[color] = static_cast<S8>(sq);
    }

    if (piece == PAWN) {
        b.pawn_material[color] += e.PIECE_VALUE[piece];
        b.phash ^= zobrist.piecesquare[piece][color][sq];

        ++b.pawns_on_file[color][COL(sq)];
        ++b.pawns_on_rank[color][ROW(sq)];

        if (color == WHITE) {
            if (IS_SQ(sq + NE)) b.pawn_ctrl[WHITE][sq + NE]++;
            if (IS_SQ(sq + NW)) b.pawn_ctrl[WHITE][sq + NW]++;
        } else {
            if (IS_SQ(sq + SE)) b.pawn_ctrl[BLACK][sq + SE]++;
            if (IS_SQ(sq + SW)) b.pawn_ctrl[BLACK][sq + SW]++;
        }
    } else {
        b.piece_material[color] += e.PIECE_VALUE[piece];
    }

    b.piece_cnt[color][piece]++;
    b.pcsq_mg[color] += e.mgPst[piece][color][sq];
    b.pcsq_eg[color] += e.egPst[piece][color][sq];
    b.hash ^= zobrist.piecesquare[piece][color][sq];
}

void clearSq(int sq) {
    assert(IS_SQ(sq));

    const U8 color = b.color[sq];
    const U8 piece = b.pieces[sq];
    assert(color < 2 && piece < 6);

    b.hash ^= zobrist.piecesquare[piece][color][sq];

    if (piece == PAWN) {
        if (color == WHITE) {
            if (IS_SQ(sq + NE)) b.pawn_ctrl[WHITE][sq + NE]--;
            if (IS_SQ(sq + NW)) b.pawn_ctrl[WHITE][sq + NW]--;
        } else {
            if (IS_SQ(sq + SE)) b.pawn_ctrl[BLACK][sq + SE]--;
            if (IS_SQ(sq + SW)) b.pawn_ctrl[BLACK][sq + SW]--;
        }

        --b.pawns_on_file[color][COL(sq)];
        --b.pawns_on_rank[color][ROW(sq)];
        b.pawn_material[color] -= e.PIECE_VALUE[piece];
        b.phash ^= zobrist.piecesquare[piece][color][sq];
    } else {
        b.piece_material[color] -= e.PIECE_VALUE[piece];
    }

    b.pcsq_mg[color] -= e.mgPst[piece][color][sq];
    b.pcsq_eg[color] -= e.egPst[piece][color][sq];
    b.piece_cnt[color][piece]--;

    b.pieces[sq] = PIECE_EMPTY;
    b.color[sq]  = COLOR_EMPTY;
}

namespace {

std::string_view next_token(std::string_view& sv) {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) {
        sv.remove_prefix(1);
    }
    const std::size_t pos = sv.find_first_of(" \t\r\n");
    if (pos == std::string_view::npos) {
        std::string_view tok = sv;
        sv = {};
        return tok;
    }
    std::string_view tok = sv.substr(0, pos);
    sv.remove_prefix(pos);
    return tok;
}

} // namespace

bool board_loadFromFen(std::string_view fen) {
    const sboard backup = b;
    clearBoard();
    clearHistoryTable();

    std::string_view placement = next_token(fen);
    if (placement.empty()) {
        b = backup;
        return false;
    }

    int col = 0;
    int row = 7;

    for (char ch : placement) {
        if (ch == '/') {
            if (row == 0) {
                b = backup;
                return false;
            }
            --row;
            col = 0;
            continue;
        }
        if (ch >= '1' && ch <= '8') {
            col += ch - '0';
            if (col > 8) {
                b = backup;
                return false;
            }
            continue;
        }
        if (col >= 8 || row < 0) {
            b = backup;
            return false;
        }

        const int sq = SET_SQ(row, col);
        switch (ch) {
        case 'K': fillSq(WHITE, KING,   sq); break;
        case 'Q': fillSq(WHITE, QUEEN,  sq); break;
        case 'R': fillSq(WHITE, ROOK,   sq); break;
        case 'B': fillSq(WHITE, BISHOP, sq); break;
        case 'N': fillSq(WHITE, KNIGHT, sq); break;
        case 'P': fillSq(WHITE, PAWN,   sq); break;
        case 'k': fillSq(BLACK, KING,   sq); break;
        case 'q': fillSq(BLACK, QUEEN,  sq); break;
        case 'r': fillSq(BLACK, ROOK,   sq); break;
        case 'b': fillSq(BLACK, BISHOP, sq); break;
        case 'n': fillSq(BLACK, KNIGHT, sq); break;
        case 'p': fillSq(BLACK, PAWN,   sq); break;
        default:
            b = backup;
            return false;
        }
        ++col;
    }

    // Side to move
    std::string_view stm_tok = next_token(fen);
    if (stm_tok == "w") {
        b.stm = WHITE;
    } else if (stm_tok == "b") {
        b.stm = BLACK;
        b.hash ^= zobrist.color;
    } else {
        b = backup;
        return false;
    }

    // Castling rights
    std::string_view castle_tok = next_token(fen);
    if (!castle_tok.empty() && castle_tok != "-") {
        for (char ch : castle_tok) {
            switch (ch) {
            case 'K': b.castle |= CASTLE_WK; break;
            case 'Q': b.castle |= CASTLE_WQ; break;
            case 'k': b.castle |= CASTLE_BK; break;
            case 'q': b.castle |= CASTLE_BQ; break;
            default: break;
            }
        }
    }
    b.hash ^= zobrist.castling[b.castle];

    // En passant square
    std::string_view ep_tok = next_token(fen);
    if (ep_tok.size() == 2 && ep_tok != "-") {
        const int ep_sq = convert_a_0x88(ep_tok);
        if (IS_SQ(ep_sq)) {
            b.ep = static_cast<S8>(ep_sq);
            b.hash ^= zobrist.ep[b.ep];
        }
    }

    // Optional halfmove clock
    std::string_view ply_tok = next_token(fen);
    if (!ply_tok.empty()) {
        int ply_val = 0;
        const auto [ptr, ec] = std::from_chars(ply_tok.data(), ply_tok.data() + ply_tok.size(), ply_val);
        if (ec == std::errc{} && ply_val >= 0 && ply_val <= 255) {
            b.ply = static_cast<U8>(ply_val);
        }
    }

    b.rep_index = 0;
    b.rep_stack[0] = b.hash;
    return true;
}

void board_display() {
    static constexpr char parray[3][7] = {
        {'K', 'Q', 'R', 'B', 'N', 'P', '.'},
        {'k', 'q', 'r', 'b', 'n', 'p', '.'},
        {'.', '.', '.', '.', '.', '.', '.'}
    };

    std::printf("   a b c d e f g h\n\n");

    for (int row = 7; row >= 0; --row) {
        std::printf("%d ", row + 1);
        for (int col = 0; col < 8; ++col) {
            const int sq = SET_SQ(row, col);
            std::printf(" %c", parray[b.color[sq]][b.pieces[sq]]);
        }
        std::printf("  %d\n", row + 1);
    }

    std::printf("\n   a b c d e f g h\n\n");
    std::fflush(stdout);
}
