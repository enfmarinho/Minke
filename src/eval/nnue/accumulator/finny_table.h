/*
 *  Minke is a UCI chess engine
 *  Copyright (C) 2026 Eduardo Marinho <eduardomarinho@pm.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <array>
#include <cstring>

#include "core/bitboard.h"
#include "core/types.h"
#include "eval/nnue/accumulator/piece_square_pov.h"
#include "eval/nnue/arch.h"

namespace minke {
class Position;
}

namespace minke::nnue::accumulator {

class FinnyTable {
  public:
    FinnyTable() { reset(); };
    ~FinnyTable() = default;

    void reset();

    const PieceSquarePov &update(const Position &pos, Color pov);

  private:
    struct FinnyTableCache {
        std::array<Bitboard, 6> pt_bb;    // [piece_type]
        std::array<Bitboard, 2> color_bb; // [color]
        PieceSquarePov perspective_acc;

        FinnyTableCache() { reset(); };
        ~FinnyTableCache() = default;

        void reset();
    };

    FinnyTableCache &get_cache(bool flip, size_t king_bucket, Color pov);

    std::array<std::array<std::array<FinnyTableCache, 2>, NUM_KING_BUCKETS>, 2>
        cache; // [flip][king_bucket_idx][pov_color]
};

} // namespace minke::nnue::accumulator
