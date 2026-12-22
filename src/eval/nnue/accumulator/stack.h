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

#include <vector>

#include "core/position.h"
#include "core/types.h"
#include "eval/nnue/accumulator/finny_table.h"
#include "eval/nnue/accumulator/state.h"

namespace minke::nnue::accumulator {

class Stack {
  public:
    Stack() = default; // TODO: resize stack at build time to `MAX_SEARCH_DEPTH`
    ~Stack() = default;
    void reset(const Position &pos);

    void pop();
    BoardObserver push();
    const State &update_top(const Position &pos);

  private:
    void update_pov(const Position &pos, Color pov);
    void update_psq_pov(const Position &pos, Color pov);
    void update_threats_pov(const Position &pos, Color pov);

    std::vector<State> m_stack;
    FinnyTable m_finny_table;
};

} // namespace minke::nnue::accumulator
