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

#include "core/position.h"
#include "core/types.h"
#include "eval/nnue/accumulator/observer.h"
#include "eval/nnue/accumulator/piece_square_pov.h"

namespace minke::nnue::accumulator {

class alignas(64) State {
  public:
    State() = default;
    State(Position& pos);
    State(const PieceSquarePov& white_pov_acc, const PieceSquarePov& black_pov_acc);
    ~State() = default;

    void update_psq(const PieceSquarePov& prev_pov_acc, Color pov);
    void refresh_psq(const PieceSquarePov& acc, Color pov);
    bool updated_psq(Color pov) const;
    bool needs_refresh_psq(Color pov) const;
    const PieceSquarePov& psq_pov(Color pov) const;

    Observer observer();

  private:
    alignas(64) std::array<PieceSquarePov, 2> m_perspective_accs;
    UpdateContext m_context;

    std::array<bool, 2> m_updated;
};

} // namespace minke::nnue::accumulator
