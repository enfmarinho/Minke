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
#include "utils/static_vector.h"

namespace minke::nnue::accumulator {

struct PieceSquare {
    Piece piece;
    Square sq;
};

struct UpdateContext {
    std::array<bool, 2> psq_needs_refresh{};
    StaticVector<PieceSquare, 2> add;
    StaticVector<PieceSquare, 2> sub;
};

struct Observer {
    UpdateContext& m_context;

    void on_king_being_moved(Square from, Square to, Color c) {}
    void on_piece_add(Piece piece, Square sq) {}
    void on_piece_remove(Piece piece, Square sq) {}
    void on_piece_move(Piece piece, Square from, Square to) {}
    void on_piece_mutate(Piece old_piece, Piece new_piece, Square sq) {}
    void on_piece_promotion(Piece old_piece, Piece new_piece, Square from, Square to) {}

    void finalize(Square white_king_sq, Square black_king_sq) {}
};

} // namespace minke::nnue::accumulator
