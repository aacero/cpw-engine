#pragma once

#include "types.h"
#include <string_view>

void board_display();
void clearBoard();
void fillSq(U8 color, U8 piece, int sq);
void clearSq(int sq);
bool board_loadFromFen(std::string_view fen);
