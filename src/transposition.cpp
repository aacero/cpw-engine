#include "transposition.h"

#include <algorithm>
#include <bit>
#include <vector>

#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#include <xmmintrin.h>
#endif

szobrist zobrist;

namespace {

std::vector<stt_entry>     tt_table;
std::vector<spawntt_entry> ptt_table;
std::vector<sevaltt_entry> ett_table;

std::size_t tt_mask  = 0;
std::size_t ptt_mask = 0;
std::size_t ett_mask = 0;

} // namespace

/* SplitMix64 PRNG for full 64-bit Zobrist entropy (deterministic seed) */
U64 rand64() {
    static U64 state = 0x9E3779B97F4A7C15ULL;
    U64 z = (state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

int tt_init() {
    for (int pnr = 0; pnr < 6; ++pnr) {
        for (int cnr = 0; cnr < 2; ++cnr) {
            for (int snr = 0; snr < 128; ++snr) {
                zobrist.piecesquare[pnr][cnr][snr] = rand64();
            }
        }
    }

    zobrist.color = rand64();

    for (int castling = 0; castling < 16; ++castling) {
        zobrist.castling[castling] = rand64();
    }

    for (int ep = 0; ep < 128; ++ep) {
        zobrist.ep[ep] = rand64();
    }

    return 0;
}

int tt_setsize(std::size_t size_bytes) {
    const std::size_t max_entries = size_bytes / sizeof(stt_entry);
    const std::size_t count = max_entries > 0 ? std::bit_floor(max_entries) : 0;

    tt_table.assign(count, stt_entry{});
    tt_mask = count > 0 ? count - 1 : 0;
    return 0;
}

void tt_clear() {
    std::fill(tt_table.begin(), tt_table.end(), stt_entry{});
}

void tt_prefetch(U64 hash) {
    if (tt_table.empty()) return;
    const stt_entry* ptr = &tt_table[static_cast<std::size_t>(hash) & tt_mask];
#if defined(__GNUC__) || defined(__clang__)
    __builtin_prefetch(ptr, 0, 0);
#elif defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
    _mm_prefetch(reinterpret_cast<const char*>(ptr), _MM_HINT_NTA);
#else
    (void)ptr;
#endif
}

int tt_probe(U8 depth, int alpha, int beta, U8* best) {
    if (tt_table.empty()) return INVALID;

    const stt_entry& entry = tt_table[static_cast<std::size_t>(b.hash) & tt_mask];
    if (entry.hash == b.hash) {
        *best = entry.bestmove;

        if (entry.depth >= depth) {
            if (entry.flags == TT_EXACT) {
                return entry.val;
            }
            if (entry.flags == TT_ALPHA && entry.val <= alpha) {
                return alpha;
            }
            if (entry.flags == TT_BETA && entry.val >= beta) {
                return beta;
            }
        }
    }

    return INVALID;
}

void tt_save(U8 depth, int val, U8 flags, U8 best) {
    if (tt_table.empty() || time_over) return;

    stt_entry& entry = tt_table[static_cast<std::size_t>(b.hash) & tt_mask];
    if (entry.hash == b.hash && entry.depth > depth) {
        return;
    }

    entry.hash     = b.hash;
    entry.val      = val;
    entry.flags    = flags;
    entry.depth    = depth;
    entry.bestmove = best;
}

int ttpawn_setsize(std::size_t size_bytes) {
    const std::size_t max_entries = size_bytes / sizeof(spawntt_entry);
    const std::size_t count = max_entries > 0 ? std::bit_floor(max_entries) : 0;

    ptt_table.assign(count, spawntt_entry{});
    ptt_mask = count > 0 ? count - 1 : 0;
    return 0;
}

void ttpawn_clear() {
    std::fill(ptt_table.begin(), ptt_table.end(), spawntt_entry{});
}

int ttpawn_probe() {
    if (ptt_table.empty()) return INVALID;

    const spawntt_entry& entry = ptt_table[static_cast<std::size_t>(b.phash) & ptt_mask];
    if (entry.hash == b.phash) {
        return entry.val;
    }

    return INVALID;
}

void ttpawn_save(int val) {
    if (ptt_table.empty()) return;

    spawntt_entry& entry = ptt_table[static_cast<std::size_t>(b.phash) & ptt_mask];
    entry.hash = b.phash;
    entry.val  = val;
}

int tteval_setsize(std::size_t size_bytes) {
    const std::size_t max_entries = size_bytes / sizeof(sevaltt_entry);
    const std::size_t count = max_entries > 0 ? std::bit_floor(max_entries) : 0;

    ett_table.assign(count, sevaltt_entry{});
    ett_mask = count > 0 ? count - 1 : 0;
    return 0;
}

void tteval_clear() {
    std::fill(ett_table.begin(), ett_table.end(), sevaltt_entry{});
}

int tteval_probe() {
    if (ett_table.empty()) return INVALID;

    const sevaltt_entry& entry = ett_table[static_cast<std::size_t>(b.hash) & ett_mask];
    if (entry.hash == b.hash) {
        return entry.val;
    }

    return INVALID;
}

void tteval_save(int val) {
    if (ett_table.empty()) return;

    sevaltt_entry& entry = ett_table[static_cast<std::size_t>(b.hash) & ett_mask];
    entry.hash = b.hash;
    entry.val  = val;
}
