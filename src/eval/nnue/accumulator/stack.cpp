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

#include "eval/nnue/accumulator/stack.h"

#include <cassert>
#include <vector>

#include "core/position.h"
#include "core/types.h"
#include "eval/nnue/accumulator/piece_square_pov.h"
#include "eval/nnue/accumulator/state.h"

namespace minke::nnue::accumulator {

void Stack::refresh(const Position &pos) {
    const auto &white_perspective_acc = m_finny_table.update(pos, WHITE);
    const auto &black_perspective_acc = m_finny_table.update(pos, BLACK);

    m_psq_stack.clear();
    m_psq_stack.emplace_back(white_perspective_acc, black_perspective_acc);

    assert(m_psq_stack.back().updated_psq(WHITE));
    assert(m_psq_stack.back().updated_psq(BLACK));
    assert(m_psq_stack.back().psq_pov(WHITE) == PieceSquarePov(pos, WHITE));
    assert(m_psq_stack.back().psq_pov(BLACK) == PieceSquarePov(pos, BLACK));
}

Observer Stack::push() {
    assert(!m_psq_stack.empty()); // NNUE must have been initialized with the 'refresh' method before pushing
    m_psq_stack.emplace_back();
    return m_psq_stack.back().observer();
}

void Stack::pop() { m_psq_stack.pop_back(); }

const State &Stack::update_top(const Position &pos) {
    update_pov(pos, WHITE);
    update_pov(pos, BLACK);
    return m_psq_stack.back();
}

void Stack::update_pov(const Position &pos, const Color pov) {
    auto head = m_psq_stack.rbegin();

    if (head->updated_psq(pov))
        return;

    if (head->needs_refresh_psq(pov)) {
        const PieceSquarePov &acc = m_finny_table.update(pos, pov);
        head->refresh_psq(acc, pov);
    } else {
        for (auto iter = m_psq_stack.rbegin() + 1; iter != m_psq_stack.rend(); ++iter) {
            if (iter->updated_psq(pov)) {
                while (iter != head) {
                    (iter - 1)->update_psq(iter->psq_pov(pov), pov);
                    --iter;
                }
                break;
            }
            if (iter->needs_refresh_psq(pov)) {
                const PieceSquarePov &acc = m_finny_table.update(pos, pov);
                head->refresh_psq(acc, pov);
                break;
            }
        }
    }
    assert(head->updated_psq(pov));
    assert(head->psq_pov(pov) == PieceSquarePov(pos, pov));
}

} // namespace minke::nnue::accumulator
