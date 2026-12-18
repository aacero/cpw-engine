#pragma once

#include "types.h"

[[nodiscard]] bool isAttacked(U8 byColor, int sq);
[[nodiscard]] bool leaperAttack(U8 byColor, int sq, U8 byPiece);
[[nodiscard]] bool straightAttack(U8 byColor, int sq, int vect);
[[nodiscard]] bool diagAttack(U8 byColor, int sq, int vect);
[[nodiscard]] bool bishAttack(U8 byColor, int sq, int vect);
