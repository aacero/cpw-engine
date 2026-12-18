#pragma once

#include "types.h"

int  move_make(smove move);
int  move_unmake(smove move);
int  move_makeNull();
int  move_unmakeNull(S8 ep);

[[nodiscard]] bool move_iscapt(smove m) noexcept;
[[nodiscard]] bool move_isprom(smove m) noexcept;
[[nodiscard]] bool move_canSimplify(smove m) noexcept;
[[nodiscard]] int  move_countLegal();
[[nodiscard]] bool move_isLegal(smove m);
