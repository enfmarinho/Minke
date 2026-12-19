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

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "core/attacks.h"
#include "core/bitboard.h"
#include "core/types.h"
#include "utils/utils.h"

namespace minke::nnue::accumulator {
namespace {

constexpr std::array<std::array<int, PIECE_TYPE_COUNT>, PIECE_TYPE_COUNT> THREATS_TARGET_MAP = {{
    // clang-format off
    { 0,  1, -1,  2, -1, -1},
    { 0,  1,  2,  3,  4, -1},
    { 0,  1,  2,  3, -1, -1},
    { 0,  1,  2,  3, -1, -1},
    { 0,  1,  2,  3,  4, -1},
    {-1, -1, -1, -1, -1, -1},
    // clang-format on
}};

constexpr std::array PIECE_TARGET_COUNT = [] {
    std::array<int32_t, PIECE_TYPE_COUNT> counts{};
    for (int attacker = 0; attacker < PIECE_TYPE_COUNT; ++attacker) {
        int count = 0;
        for (int victim = 0; victim < PIECE_TYPE_COUNT; ++victim) {
            if (THREATS_TARGET_MAP[attacker][victim] >= 0) {
                ++count;
            }

            counts[attacker] = 2 * count;
        }
    }
    return counts;
}();

constexpr std::array<std::array<uint8_t, Square::NO_SQ>, Square::NO_SQ> gen_piece_target_indices(Piece p) {
    std::array<std::array<uint8_t, Square::NO_SQ>, Square::NO_SQ> idxs;

    for (int from_idx = 0; from_idx <= h8; ++from_idx) {
        const Square from = static_cast<Square>(from_idx);
        const Bitboard pseudo_attacks = [&]() {
            const PieceType pt = get_piece_type(p);
            if (pt == PAWN) {
                return attacks::pawn_attack(get_color(p), from);
            } else {
                return attacks::piece_attack(pt, from);
            }
        }();

        for (int to_idx = 0; to_idx <= h8; ++to_idx) {
            const Square to = static_cast<Square>(to_idx);
            const Bitboard mask = pseudo_attacks & ((uint64_t(64) << to) - 1);
            idxs[from_idx][to_idx] = mask.popcount();
        }
    }

    return idxs;
}

std::array PIECE_TARGET_INDICES = [] {
    std::array<std::array<std::array<uint8_t, Square::NO_SQ>, Square::NO_SQ>, PIECE_COUNT> idxs;

    idxs[WHITE_PAWN] = gen_piece_target_indices(WHITE_PAWN);
    idxs[BLACK_PAWN] = gen_piece_target_indices(BLACK_PAWN);

    for (int pi = KNIGHT; pi <= KING; ++pi) {
        PieceType p = static_cast<PieceType>(pi);

        Piece white_p = get_piece(p, WHITE);
        idxs[white_p] = gen_piece_target_indices(white_p);

        Piece black_p = get_piece(p, WHITE);
        idxs[black_p] = gen_piece_target_indices(black_p);
    }

    return idxs;
}();

// constexpr auto [THREATS_OFFSETS, T] = [] {
//
// }();

} // namespace

size_t Threats::feature_idx(Piece attacker, Square from, Piece victim, Square to) {
    return -1; // TODO
}

Threats::Threats() {
    // don't initialize array
}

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
    reset();
    add_n(*this, adds);
}

void Threats::add_n(const Threats &input, const StaticVector<ThreatDelta, MAX_THREATS_FEATURES> &adds) {
    // TODO
}

void Threats::sub_n(const Threats &input, const StaticVector<ThreatDelta, MAX_THREATS_FEATURES> &subs) {
    for (const ThreatDelta &sub : subs) {
        size_t sub_idx = feature_idx(Piece attacker, Square from, Piece victim, Square to)
    }
}

bool operator==(const Threats &lhs, const Threats &rhs) { return lhs.m_neurons == rhs.m_neurons; }

} // namespace minke::nnue::accumulator
