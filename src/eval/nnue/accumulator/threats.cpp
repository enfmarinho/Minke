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

#include <algorithm>
#include <array>
#include <cstdint>

#include "core/attacks.h"
#include "core/bitboard.h"
#include "core/types.h"
#include "eval/nnue/arch.h"
#include "eval/nnue/simd.h"
#include "utils/utils.h"

namespace minke::nnue::accumulator {
namespace {

constexpr std::array<std::array<int, PIECE_TYPE_COUNT>, PIECE_TYPE_COUNT> THREATS_TARGET_MAP = {{
    // clang-format off
    {-1,  0, -1,  1, -1, -1},
    { 0,  1,  2,  3,  4, -1},
    { 0,  1,  2,  3, -1, -1},
    { 0,  1,  2,  3, -1, -1},
    { 0,  1,  2,  3,  4, -1},
    {-1, -1, -1, -1, -1, -1},
    // clang-format on
}};

constexpr std::array PIECE_TARGET_COUNT = [] {
    std::array<int32_t, PIECE_TYPE_COUNT> counts{};
    for (size_t attacker = 0; attacker < PIECE_TYPE_COUNT; ++attacker) {
        int count = 0;
        for (size_t victim = 0; victim < PIECE_TYPE_COUNT; ++victim) {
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
        const Bitboard pseudo_attacks = attacks::piece_attack(p, from);

        for (int to_idx = 0; to_idx <= h8; ++to_idx) {
            const Square to = static_cast<Square>(to_idx);
            const Bitboard mask = pseudo_attacks & ((1ULL << to) - 1);
            idxs[from_idx][to_idx] = mask.popcount();
        }
    }

    return idxs;
}

std::array PAWN_PAIR_MASKS = []() {
    std::array<Bitboard, NO_SQ> masks;
    for (int sqi = a1; sqi <= h8; ++sqi) {
        const Square sq = static_cast<Square>(sqi);
        Bitboard files = Bitboard::file(sq);
        const int file = get_file(sq);
        if (file > 0) {
            files |= Bitboard::FILE_A << (file - 1);
        }
        if (file < 7) {
            files |= Bitboard::FILE_A << (file + 1);
        }
        files &= ~(Bitboard::RANK_1 | Bitboard::RANK_8);
        files.unset_sq(sq);
        masks[sqi] = files;
    }
    return masks;
}();

size_t get_pawn_id(Color color, Square sq) { return 48 * static_cast<int>(color) + static_cast<int>(sq) - a2; }

std::array PIECE_TARGET_INDICES = [] {
    std::array<std::array<std::array<uint8_t, Square::NO_SQ>, Square::NO_SQ>, PIECE_COUNT> idxs;

    idxs[WHITE_PAWN] = gen_piece_target_indices(WHITE_PAWN);
    idxs[BLACK_PAWN] = gen_piece_target_indices(BLACK_PAWN);

    for (int pi = KNIGHT; pi <= KING; ++pi) {
        PieceType p = static_cast<PieceType>(pi);

        Piece white_p = get_piece(p, WHITE);
        idxs[white_p] = gen_piece_target_indices(white_p);

        Piece black_p = get_piece(p, BLACK);
        idxs[black_p] = gen_piece_target_indices(black_p);
    }

    return idxs;
}();

std::array PIECE_SPAN = [] {
    std::array<int, PIECE_COUNT> piece_span;

    auto span_of = [](Piece p) -> size_t {
        size_t span = 0;
        const PieceType pt = get_piece_type(p);
        for (int sqi = a1; sqi <= h8; ++sqi) {
            const Square sq = static_cast<Square>(sqi);
            if (pt == PAWN) {
                const int rank = get_rank(sq);
                if (rank == 0 || rank == 7) {
                    continue;
                }
            }
            span += attacks::piece_attack(p, sq).popcount();
        }
        return span;
    };

    for (int pt_i = PAWN; pt_i <= KING; ++pt_i) {
        const PieceType pt = static_cast<PieceType>(pt_i);
        const Piece white_p = get_piece(pt, WHITE);
        const Piece black_p = get_piece(pt, BLACK);
        piece_span[white_p] = span_of(white_p);
        piece_span[black_p] = span_of(black_p);
    }

    return piece_span;
}();

std::array BASE_START = [] {
    std::array<int, PIECE_COUNT> base_start;

    int count = 0;
    for (int piece_i = WHITE_PAWN; piece_i <= BLACK_KING; ++piece_i) {
        base_start[piece_i] = count;
        count += PIECE_TARGET_COUNT[get_piece_type(static_cast<Piece>(piece_i))] * PIECE_SPAN[piece_i];
    }

    return base_start;
}();

std::array THREAT_OFFSETS = []() {
    std::array<std::array<int, Square::NO_SQ>, PIECE_COUNT> offsets{};

    auto fill = [&offsets](Piece p) {
        int count = 0;
        for (int sqi = a1; sqi <= h8; ++sqi) {
            const Square sq = static_cast<Square>(sqi);
            offsets[p][sq] = count;
            const PieceType pt = get_piece_type(p);
            if (pt == PAWN) {
                const int rank = get_rank(sq);
                if (rank == 0 || rank == 7) {
                    continue;
                }
            }
            count += attacks::piece_attack(p, sq).popcount();
        }
    };

    for (int pt_i = PAWN; pt_i <= KING; ++pt_i) {
        const PieceType pt = static_cast<PieceType>(pt_i);
        fill(get_piece(pt, WHITE));
        fill(get_piece(pt, BLACK));
    }

    return offsets;
}();

std::array THREAT_PAIR_BASE = []() {
    std::array<std::array<std::array<int, 2>, PIECE_COUNT>, PIECE_COUNT> bases{};

    for (int attacker_i = WHITE_PAWN; attacker_i <= BLACK_KING; ++attacker_i) {
        const Piece attacker = static_cast<Piece>(attacker_i);
        const PieceType attacker_pt = get_piece_type(attacker);

        for (int victim_i = WHITE_PAWN; victim_i <= BLACK_KING; ++victim_i) {
            const Piece victim = static_cast<Piece>(victim_i);
            const PieceType victim_pt = get_piece_type(victim);

            const int map = THREATS_TARGET_MAP[attacker_pt][victim_pt];
            const bool enemy = get_color(attacker) != get_color(victim);
            const bool excluded = map < 0;
            const bool semi_excluded = attacker_pt == victim_pt && (enemy || attacker_pt != PAWN);

            const int slot = get_color(victim) * (PIECE_TARGET_COUNT[attacker_pt] / 2) + map;
            int base = BASE_START[attacker] + slot * PIECE_SPAN[attacker];
            bases[attacker][victim][0] = excluded ? THREAT_INDEX_NONE : base;
            bases[attacker][victim][1] = (excluded || semi_excluded) ? THREAT_INDEX_NONE : base;
        }
    }

    return bases;
}();

constexpr size_t MAX_REFRESH_FEATURES = MAX_THREATS_FEATURES + MAX_PAWN_PAIR_FEATURES;

template <size_t MAX_ADDS, size_t MAX_SUBS>
void apply_threat_rows(int16_t *neurons, const StaticVector<size_t, MAX_ADDS> &add_idxs,
                       const StaticVector<size_t, MAX_SUBS> &sub_idxs) {
#if USE_SIMD
    using namespace simd;

#ifdef USE_AVX512
    constexpr size_t NUM_REGISTERS = L1_SIZE / CHUNK_SIZE_16BIT;
#else
    constexpr size_t NUM_REGISTERS = 8;
#endif
    static_assert(L1_SIZE % (NUM_REGISTERS * CHUNK_SIZE_16BIT) == 0);

    vepi16 threat_regs[NUM_REGISTERS];

    for (size_t idx = 0; idx < L1_SIZE; idx += NUM_REGISTERS * CHUNK_SIZE_16BIT) {
        // Init registers with the current threat accumulator
        for (size_t i = 0; i < NUM_REGISTERS; ++i) {
            threat_regs[i] = load_i16(&neurons[idx + i * CHUNK_SIZE_16BIT]);
        }

        const size_t fused_updates = std::min(add_idxs.size(), sub_idxs.size());
        for (size_t k = 0; k < fused_updates; ++k) {
            const int8_t *add_weights = &network.ft_threat_weights[add_idxs[k]];
            const int8_t *sub_weights = &network.ft_threat_weights[sub_idxs[k]];
            for (size_t i = 0; i < NUM_REGISTERS; ++i) {
                const size_t column = idx + i * CHUNK_SIZE_16BIT;
                threat_regs[i] = add_i16(threat_regs[i],
                                         sub_i16(cvt_i8_i16(add_weights + column), cvt_i8_i16(sub_weights + column)));
            }
        }
        for (size_t k = fused_updates; k < add_idxs.size(); ++k) {
            const int8_t *add_weights = &network.ft_threat_weights[add_idxs[k]];
            for (size_t i = 0; i < NUM_REGISTERS; ++i) {
                const size_t column = idx + i * CHUNK_SIZE_16BIT;
                threat_regs[i] = add_i16(threat_regs[i], cvt_i8_i16(add_weights + column));
            }
        }
        for (size_t k = fused_updates; k < sub_idxs.size(); ++k) {
            const int8_t *sub_weights = &network.ft_threat_weights[sub_idxs[k]];
            for (size_t i = 0; i < NUM_REGISTERS; ++i) {
                const size_t column = idx + i * CHUNK_SIZE_16BIT;
                threat_regs[i] = sub_i16(threat_regs[i], cvt_i8_i16(sub_weights + column));
            }
        }

        for (size_t i = 0; i < NUM_REGISTERS; ++i) {
            store_i16(&neurons[idx + i * CHUNK_SIZE_16BIT], threat_regs[i]);
        }
    }
#else
    const size_t fused_updates = std::min(add_idxs.size(), sub_idxs.size());
    for (size_t k = 0; k < fused_updates; ++k) {
        const size_t add_idx = add_idxs[k];
        const size_t sub_idx = sub_idxs[k];
        for (int column = 0; column < L1_SIZE; ++column) {
            neurons[column] +=
                network.ft_threat_weights[add_idx + column] - network.ft_threat_weights[sub_idx + column];
        }
    }
    for (size_t k = fused_updates; k < add_idxs.size(); ++k) {
        const size_t add_idx = add_idxs[k];
        for (int column = 0; column < L1_SIZE; ++column) {
            neurons[column] += network.ft_threat_weights[add_idx + column];
        }
    }
    for (size_t k = fused_updates; k < sub_idxs.size(); ++k) {
        const size_t sub_idx = sub_idxs[k];
        for (int column = 0; column < L1_SIZE; ++column) {
            neurons[column] -= network.ft_threat_weights[sub_idx + column];
        }
    }
#endif
}

bool keep_same_type(const ThreatDelta delta, Color pov, Square king_sq) {
    const PieceType attacker_pt = get_piece_type(delta.attacker);
    const PieceType victim_pt = get_piece_type(delta.victim);
    if (attacker_pt != victim_pt) {
        return true;
    }

    int from = delta.from;
    int to = delta.to;
    if (pov == BLACK) {
        from ^= 56;
        to ^= 56;
    }
    if (should_flip(king_sq)) {
        from ^= 7;
        to ^= 7;
    }
    return from > to;
}

} // namespace

Bitboard pawn_pair_mask(Square sq) { return PAWN_PAIR_MASKS[sq]; }

size_t Threats::feature_idx(const ThreatDelta delta, const Color pov, const Square king_sq) {
    int attacker = delta.attacker;
    int victim = delta.victim;
    int from = delta.from;
    int to = delta.to;
    if (pov == BLACK) {
        // flip color
        attacker += (attacker < COLOR_OFFSET ? COLOR_OFFSET : -COLOR_OFFSET);
        victim += (victim < COLOR_OFFSET ? COLOR_OFFSET : -COLOR_OFFSET);

        // flip rank
        from ^= 56;
        to ^= 56;
    }
    if (should_flip(king_sq)) {
        // flip file
        from ^= 7;
        to ^= 7;
    }

    const bool forward = from < to;
    const int idx = THREAT_PAIR_BASE[attacker][victim][forward] //
                    + THREAT_OFFSETS[attacker][from]            //
                    + PIECE_TARGET_INDICES[attacker][from][to];
    return idx * L1_SIZE;
}

size_t Threats::pawn_pair_feature_idx(Color color, Square sq, Color paired_color, Square paired_sq, Color pov,
                                      Square king_sq) {
    int pov_sq = sq;
    int pov_paired_sq = paired_sq;
    if (pov == BLACK) {
        pov_sq ^= 56;
        pov_paired_sq ^= 56;
    }
    if (should_flip(king_sq)) {
        pov_sq ^= 7;
        pov_paired_sq ^= 7;
    }

    const Color pov_color = static_cast<Color>(color ^ pov);
    const Color pov_paired_color = static_cast<Color>(paired_color ^ pov);

    const int id_a = get_pawn_id(pov_color, static_cast<Square>(pov_sq));
    const int id_b = get_pawn_id(pov_paired_color, static_cast<Square>(pov_paired_sq));
    const int hi = std::max(id_a, id_b);
    const int lo = std::min(id_a, id_b);
    const int pair_idx = hi * (hi - 1) / 2 + lo;
    return (TI_FEATURE_COUNT + pair_idx) * L1_SIZE;
}

bool Threats::valid_target(const Piece attacker, const Piece victim) {
    return THREATS_TARGET_MAP[get_piece_type(attacker)][get_piece_type(victim)] >= 0;
}

Threats::Threats() {
    // don't initialize array
}

Threats::Threats(const Position &pos, Color c) {
    reset();

    const Bitboard occ = pos.occ_bb();
    const Square king_sq = pos.king_sq(c);

    StaticVector<size_t, MAX_REFRESH_FEATURES> add_idxs;
    Bitboard pieces = occ;
    while (pieces) {
        const Square from = pieces.poplsb();
        const Piece attacker = pos.piece_at(from);
        const PieceType pt = get_piece_type(attacker);
        if (pt == KING) {
            continue;
        }

        const Bitboard attacks = attacks::piece_attack(attacker, from, occ);

        Bitboard victims = attacks & occ;
        victims.unset_sq(from);
        while (victims) {
            const Square to = victims.poplsb();
            const Piece victim = pos.piece_at(to);
            const ThreatDelta delta{attacker, from, victim, to};
            if (!valid_target(attacker, victim) || !keep_same_type(delta, c, king_sq)) {
                continue;
            }

            add_idxs.push(feature_idx(delta, c, king_sq));
        }
    }

    Bitboard white_pawns = pos.piece_bb(WHITE_PAWN);
    Bitboard black_pawns = pos.piece_bb(BLACK_PAWN);
    while (white_pawns) {
        const Square from = white_pawns.poplsb();
        const Bitboard mask = pawn_pair_mask(from);

        Bitboard friendly = mask & white_pawns;
        while (friendly) {
            add_idxs.push(pawn_pair_feature_idx(WHITE, from, WHITE, friendly.poplsb(), c, king_sq));
        }

        Bitboard enemy = mask & black_pawns;
        while (enemy) {
            add_idxs.push(pawn_pair_feature_idx(WHITE, from, BLACK, enemy.poplsb(), c, king_sq));
        }
    }
    while (black_pawns) {
        const Square from = black_pawns.poplsb();
        Bitboard friendly = pawn_pair_mask(from) & black_pawns;
        while (friendly) {
            add_idxs.push(pawn_pair_feature_idx(BLACK, from, BLACK, friendly.poplsb(), c, king_sq));
        }
    }

    StaticVector<size_t, 1> sub_idxs;
    apply_threat_rows(m_neurons.data(), add_idxs, sub_idxs);
}

void Threats::apply(const Threats &prev, const StaticVector<ThreatDelta, MAX_THREATS_FEATURES> &adds,
                    const StaticVector<ThreatDelta, MAX_THREATS_FEATURES> &subs,
                    const StaticVector<PawnPairDelta, MAX_PAWN_PAIR_FEATURES> &pawn_adds,
                    const StaticVector<PawnPairDelta, MAX_PAWN_PAIR_FEATURES> &pawn_subs, Color pov, Square king_sq) {
    m_neurons = prev.m_neurons;

    StaticVector<size_t, MAX_THREATS_FEATURES + MAX_PAWN_PAIR_FEATURES> add_idxs;
    StaticVector<size_t, MAX_THREATS_FEATURES + MAX_PAWN_PAIR_FEATURES> sub_idxs;

    for (const ThreatDelta &add : adds) {
        if (keep_same_type(add, pov, king_sq)) {
            add_idxs.push(feature_idx(add, pov, king_sq));
        }
    }
    for (const PawnPairDelta &add : pawn_adds) {
        add_idxs.push(pawn_pair_feature_idx(add.color, add.sq, add.paired_color, add.paired_sq, pov, king_sq));
    }
    for (const ThreatDelta &sub : subs) {
        if (keep_same_type(sub, pov, king_sq)) {
            sub_idxs.push(feature_idx(sub, pov, king_sq));
        }
    }
    for (const PawnPairDelta &sub : pawn_subs) {
        sub_idxs.push(pawn_pair_feature_idx(sub.color, sub.sq, sub.paired_color, sub.paired_sq, pov, king_sq));
    }

    apply_threat_rows(m_neurons.data(), add_idxs, sub_idxs);
}

bool operator==(const Threats &lhs, const Threats &rhs) { return lhs.m_neurons == rhs.m_neurons; }

} // namespace minke::nnue::accumulator
