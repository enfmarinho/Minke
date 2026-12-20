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
#include "eval/nnue/accumulator/psq.h"
#include "eval/nnue/accumulator/state.h"

namespace minke::nnue::accumulator {

void Stack::reset(const Position &pos) {
    const auto &white_perspective_acc = m_finny_table.update(pos, WHITE);
    const auto &black_perspective_acc = m_finny_table.update(pos, BLACK);

    m_stack.clear();
    m_stack.emplace_back(white_perspective_acc, black_perspective_acc);

    m_stack.back().refresh_threats(Threats(pos, WHITE), WHITE);
    m_stack.back().refresh_threats(Threats(pos, BLACK), BLACK);

    assert(m_stack.back().psq_updated(WHITE));
    assert(m_stack.back().psq_updated(BLACK));
    assert(m_stack.back().psq_pov(WHITE) == Psq(pos, WHITE));
    assert(m_stack.back().psq_pov(BLACK) == Psq(pos, BLACK));
}

BoardObserver Stack::push() {
    assert(!m_stack.empty()); // NNUE must have been initialized with the 'refresh' method before pushing
    m_stack.emplace_back();
    return m_stack.back().observer();
}

void Stack::pop() { m_stack.pop_back(); }

const State &Stack::update_top(const Position &pos) {
    update_pov(pos, WHITE);
    update_pov(pos, BLACK);
    return m_stack.back();
}

void Stack::update_pov(const Position &pos, Color pov) {
    update_psq_pov(pos, pov);
    update_threats_pov(pos, pov);
}

void Stack::update_psq_pov(const Position &pos, const Color pov) {
    auto head = m_stack.rbegin();

    if (head->psq_updated(pov)) {
        return;
    }

    if (head->psq_needs_refresh(pov)) {
        const Psq &acc = m_finny_table.update(pos, pov);
        head->refresh_psq(acc, pov);
    } else {
        for (auto iter = m_stack.rbegin() + 1; iter != m_stack.rend(); ++iter) {
            if (iter->psq_updated(pov)) {
                while (iter != head) {
                    (iter - 1)->update_psq(iter->psq_pov(pov), pov);
                    --iter;
                }
                break;
            }
            if (iter->psq_needs_refresh(pov)) {
                const Psq &acc = m_finny_table.update(pos, pov);
                head->refresh_psq(acc, pov);
                break;
            }
        }
    }
    assert(head->psq_updated(pov));
    assert(head->psq_pov(pov) == Psq(pos, pov));
}

void Stack::update_threats_pov(const Position &pos, Color pov) {
    auto head = m_stack.rbegin();
    if (head->threats_updated(pov)) {
        return;
    }

    ///// ===== TODO for first test
    head->refresh_threats(Threats(pos, pov), pov);
    return;
    ///// ===== TODO for first test

    if (head->threats_needs_refresh(pov)) {
        head->refresh_threats(Threats(pos, pov), pov);
    } else {
        for (auto iter = m_stack.rbegin() + 1; iter != m_stack.rend(); ++iter) {
            if (iter->threats_updated(pov)) {
                while (iter != head) {
                    (iter - 1)->update_threats(iter->threats_pov(pov), pov);
                    --iter;
                }
                break;
            }
            if (iter->threats_needs_refresh(pov)) {
                head->refresh_threats(Threats(pos, pov), pov);
                break;
            }
        }
    }
    assert(head->threats_updated(pov));
    assert(head->threats_pov(pov) == Threats(pos, pov));
}

} // namespace minke::nnue::accumulator
