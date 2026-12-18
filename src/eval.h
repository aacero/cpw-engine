#pragma once

#include "types.h"
#include <string_view>

void setDefaultEval();
void setBasicValues();
void setSquaresNearKing();
void setPcsq();
void correctValues();
void readIniFile();
void processIniString(std::string_view line);

[[nodiscard]] int  eval(int alpha, int beta, bool use_hash);
[[nodiscard]] bool isPiece(U8 color, U8 piece, int sq) noexcept;
[[nodiscard]] int  getTropism(int sq1, int sq2) noexcept;
void printEval();
void printEvalFactor(int wh, int bl);
