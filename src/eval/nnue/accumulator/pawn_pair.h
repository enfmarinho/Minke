/*
 *  Minke is a UCI chess engine
 *  Copyright (C) 2026 Eduardo Marinho <eduardomarinho@pm.me>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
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

#include "core/bitboard.h"
#include "core/position.h"
#include "core/types.h"
#include "utils/static_vector.h"

namespace minke::nnue::accumulator {

constexpr int MAX_PP_FEATURES = 128;

struct PawnPairDelta {
    Color color;
    Square sq;
    Color paired_color;
    Square paired_sq;
};

Bitboard pawn_pair_bb(Square sq);

size_t pawn_pair_feature_idx(Color color, Square sq, Color paired_color, Square paired_sq, Color pov, Square king_sq);

template <typename Board>
void append_pawn_pairs_with(const Board &board, Color color, Square sq,
                            StaticVector<PawnPairDelta, MAX_PP_FEATURES> &out) {
    Bitboard partners = pawn_pair_bb(sq) & board.piece_bb(PAWN);
    partners.unset_sq(sq);

    const Bitboard white_pawns = board.piece_bb(WHITE_PAWN);
    while (partners) {
        const Square paired_sq = partners.poplsb();
        const Color paired_color = (white_pawns.is_set(paired_sq) ? WHITE : BLACK);
        out.push(PawnPairDelta{color, sq, paired_color, paired_sq});
    }
}

void append_active_pawn_pairs(const Position &pos, StaticVector<PawnPairDelta, MAX_PP_FEATURES> &out);

} // namespace minke::nnue::accumulator
