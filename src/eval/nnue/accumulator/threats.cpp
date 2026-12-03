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

#include "eval/nnue/accumulator/threats.h"

#include <cstddef>
#include <optional>

#include "core/types.h"

namespace minke::nnue::accumulator {

Threats::Threats(const Position &pos, Color c) {
    StaticVector<size_t, MAX_THREATS_FEATURES> adds;
    for (int sqi1 = a1; sqi1 <= h8; ++sqi1) {
        const Square sq1 = static_cast<Square>(sqi1);
        const Piece attacker = pos.piece_at(sq1);
        if (attacker == PIECE_NONE) {
            continue;
        }
        for (int sqi2 = a1; sqi2 <= h8; ++sqi2) {
            if (sqi2 == sqi1) {
                continue;
            }
            const Square sq2 = static_cast<Square>(sqi2);
            const Piece victim = pos.piece_at(sq2);
            if (victim == PIECE_NONE) {
                continue;
            }
            const std::optional<size_t> index = feature_idx(attacker, sq1, victim, sq2);
            if (index.has_value()) {
                adds.push(index.value());
            }
        }
    }
}

void Threats::add_n(const Threats &input, const StaticVector<size_t, MAX_THREATS_FEATURES> &add) {
    // TODO
}

void Threats::sub_n(const Threats &input, const StaticVector<size_t, MAX_THREATS_FEATURES> &sub) {
    // TODO
}

bool operator==(const Threats &lhs, const Threats &rhs) { return lhs.m_neurons == rhs.m_neurons; }

} // namespace minke::nnue::accumulator
