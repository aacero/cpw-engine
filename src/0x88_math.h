#pragma once

#include "types.h"

/* row identifiers */
inline constexpr int ROW_1 = A1 >> 4;
inline constexpr int ROW_2 = A2 >> 4;
inline constexpr int ROW_3 = A3 >> 4;
inline constexpr int ROW_4 = A4 >> 4;
inline constexpr int ROW_5 = A5 >> 4;
inline constexpr int ROW_6 = A6 >> 4;
inline constexpr int ROW_7 = A7 >> 4;
inline constexpr int ROW_8 = A8 >> 4;

/* column identifiers */
inline constexpr int COL_A = A1 & 7;
inline constexpr int COL_B = B1 & 7;
inline constexpr int COL_C = C1 & 7;
inline constexpr int COL_D = D1 & 7;
inline constexpr int COL_E = E1 & 7;
inline constexpr int COL_F = F1 & 7;
inline constexpr int COL_G = G1 & 7;
inline constexpr int COL_H = H1 & 7;

/* direction vectors */
inline constexpr int NORTH =  16;
inline constexpr int NN    =  NORTH + NORTH;
inline constexpr int SOUTH = -16;
inline constexpr int SS    =  SOUTH + SOUTH;
inline constexpr int EAST  =   1;
inline constexpr int WEST  =  -1;
inline constexpr int NE    =  17;
inline constexpr int SW    = -17;
inline constexpr int NW    =  15;
inline constexpr int SE    = -15;

/* 0x88 coordinate helpers (inline constexpr — free of macro precedence hazards) */
[[nodiscard]] inline constexpr int SET_SQ(int row, int col) noexcept {
    return (row << 4) | col;
}

[[nodiscard]] inline constexpr bool IS_SQ(int sq) noexcept {
    return (sq & 0x88) == 0;
}

[[nodiscard]] inline constexpr int COL(int sq) noexcept {
    return sq & 7;
}

[[nodiscard]] inline constexpr int ROW(int sq) noexcept {
    return sq >> 4;
}

[[nodiscard]] inline constexpr bool SAME_COL(int sq1, int sq2) noexcept {
    return COL(sq1) == COL(sq2);
}

[[nodiscard]] inline constexpr bool SAME_ROW(int sq1, int sq2) noexcept {
    return ROW(sq1) == ROW(sq2);
}
