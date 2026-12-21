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

#include <array>

#include "core/types.h"
#include "eval/nnue/accumulator/pawn_pair.h"
#include "eval/nnue/accumulator/threats.h"
#include "eval/nnue/arch.h"
#include "utils/static_vector.h"

namespace minke::nnue::accumulator {

struct UpdateContext {
    std::array<bool, 2> psq_needs_refresh{};
    StaticVector<PieceSquare, 2> add{};
    StaticVector<PieceSquare, 2> sub{};

    std::array<bool, 2> threats_needs_refresh{};
    StaticVector<ThreatDelta, MAX_THREATS_FEATURES> threats_added;
    StaticVector<ThreatDelta, MAX_THREATS_FEATURES> threats_removed;

    StaticVector<ThreatDelta, MAX_PP_FEATURES> pawn_pairs_added;
    StaticVector<ThreatDelta, MAX_PP_FEATURES> pawn_pairs_removed;

    std::array<Square, 2> king_sqs{};
};

struct BoardObserver {
    UpdateContext& m_context;

    inline void on_king_being_moved(Square from, Square to, Color c) {
        m_context.psq_needs_refresh[c] |= should_flip(from) != should_flip(to);
        m_context.psq_needs_refresh[c] |= king_bucket_idx(from, c) != king_bucket_idx(to, c);
        m_context.threats_needs_refresh[c] = should_flip(from) != should_flip(to);
        m_context.king_sqs[c] = to;
    }

    inline void on_piece_add(const Position& pos, Piece piece, Square sq) {
        cache_king_sqs(pos);
        m_context.add.push({piece, sq});

        collect_change<true>(pos, piece, sq);
    }

    inline void on_piece_remove(const Position& pos, Piece piece, Square sq) {
        cache_king_sqs(pos);
        m_context.sub.push({piece, sq});

        collect_change<false>(pos, piece, sq);
    }

    inline void on_piece_move(const Position& pos, Piece piece, Square from, Square to) {
        cache_king_sqs(pos);
        m_context.add.push({piece, to});
        m_context.sub.push({piece, from});

        collect_move(pos, piece, piece, from, to);
    }

    inline void on_piece_mutate(const Position& pos, Piece old_piece, Piece new_piece, Square sq) {
        cache_king_sqs(pos);
        m_context.add.push({new_piece, sq});
        m_context.sub.push({old_piece, sq});

        collect_mutate(pos, old_piece, new_piece, sq);
    }

    inline void on_piece_promotion(const Position& pos, Piece old_piece, Piece new_piece, Square from, Square to) {
        cache_king_sqs(pos);
        m_context.add.push({new_piece, to});
        m_context.sub.push({old_piece, from});

        collect_move(pos, old_piece, new_piece, from, to);
    }

    inline void finalize(Square white_king_sq, Square black_king_sq) {
        m_context.king_sqs[WHITE] = white_king_sq;
        m_context.king_sqs[BLACK] = black_king_sq;
    }

  private:
    void cache_king_sqs(const Position& pos);

    template <bool add>
    void collect_change(const Position& pos, Piece piece, Square sq);
    void collect_move(const Position& pos, Piece old_piece, Piece new_piece, Square from, Square to);
    void collect_mutate(const Position& pos, Piece old_piece, Piece new_piece, Square sq);
};

} // namespace minke::nnue::accumulator
