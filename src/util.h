#pragma once

#include "types.h"
#include <string>
#include <string_view>

void        convert_0x88_a(int sq, char* a) noexcept;
int         convert_a_0x88(std::string_view a) noexcept;
std::string algebraic_writemove(smove m);
bool        algebraic_moves(std::string_view moves);
smove       strToMove(std::string_view a);

void        perft_start(std::string_view command);
U64         perft(U8 depth);

void        util_bench(std::string_view command);
std::string util_pv();
