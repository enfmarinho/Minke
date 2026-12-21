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

#include <cstdint>
#include <cstring>
#include <span>

#include "core/bitboard.h"
#include "core/position.h"
#include "core/types.h"
#include "eval/nnue/arch.h"
#include "utils/static_vector.h"

namespace minke::nnue::accumulator {

constexpr int THREAT_INDEX_NONE = -1;

constexpr size_t MAX_THREATS_FEATURES = 256;
constexpr size_t MAX_PAWN_PAIR_FEATURES = 128;

struct PawnPairDelta {
    Color color;
    Square sq;
    Color paired_color;
    Square paired_sq;
};

Bitboard pawn_pair_mask(Square sq);

struct ThreatDelta {
    Piece attacker;
    Square from;
    Piece victim;
    Square to;
};

class alignas(64) Threats {
  public:
    static size_t feature_idx(ThreatDelta delta, Color pov, Square king_sq);
    static size_t pawn_pair_feature_idx(Color color, Square sq, Color paired_color, Square paired_sq, Color pov,
                                        Square king_sq);
    static bool valid_target(Piece attacker, Piece victim);

    Threats();
    Threats(const Position &pos, Color c);
    ~Threats() = default;

    inline void reset() { std::memset(&m_neurons, 0, sizeof(m_neurons)); }

    std::span<const int16_t, L1_SIZE> neurons() const { return m_neurons; }

    void apply(const Threats &prev, const StaticVector<ThreatDelta, MAX_THREATS_FEATURES> &adds,
               const StaticVector<ThreatDelta, MAX_THREATS_FEATURES> &subs,
               const StaticVector<PawnPairDelta, MAX_PAWN_PAIR_FEATURES> &pawn_adds,
               const StaticVector<PawnPairDelta, MAX_PAWN_PAIR_FEATURES> &pawn_subs, Color pov, Square king_sq);

    friend bool operator==(const Threats &lhs, const Threats &rhs);

  private:
    std::array<int16_t, L1_SIZE> m_neurons;
};

} // namespace minke::nnue::accumulator
