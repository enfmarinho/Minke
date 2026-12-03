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

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>

#include "core/position.h"
#include "core/types.h"
#include "eval/nnue/arch.h"
#include "utils/static_vector.h"

namespace minke::nnue::accumulator {

constexpr size_t MAX_THREATS_FEATURES = 128;

struct ThreatDelta {
    Piece attacker;
    Square from;
    Piece victim;
    Square to;
};

class alignas(64) Threats {
  public:
    static inline std::optional<size_t> feature_idx(Piece attacker, Square from, Piece victim, Square to) {
        return std::nullopt; // TODO
    }

    Threats() = default;
    Threats(const Position &pos, Color c);
    ~Threats() = default;

    inline void reset() { std::memset(&m_neurons, 0, sizeof(m_neurons)); }

    void add_n(const Threats &input, const StaticVector<size_t, MAX_THREATS_FEATURES> &add);
    void sub_n(const Threats &input, const StaticVector<size_t, MAX_THREATS_FEATURES> &sub);

    friend bool operator==(const Threats &lhs, const Threats &rhs);

  private:
    std::array<int16_t, L1_SIZE> m_neurons;
};

} // namespace minke::nnue::accumulator
