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

#include "search/correction.h"

#include "core/move.h"
#include "core/position.h"
#include "core/types.h"
#include "search/search.h"
#include "uci/tune.h"

namespace minke {
using namespace minke::tunable;

static inline size_t cont_corr_idx(const PieceMove pmove) {
    return (static_cast<size_t>(pmove.piece) << 6) | static_cast<size_t>(pmove.move.to());
};

void CorrectionHistory::reset() {
    auto clear = [](auto& arr) {
        for (auto& e : arr) {
            e.value.store(0, std::memory_order::relaxed);
        }
    };

    for (auto& pov : m_pov_tables) {
        clear(pov.pawn);
        clear(pov.white_nonpawn);
        clear(pov.black_nonpawn);
        clear(pov.major_pieces);
    }

    for (auto& row : m_cont_corr) {
        clear(row);
    }
}

void CorrectionHistory::update(const ThreadData& td, Position& position, const int depth, const int ply,
                               const int diff) {
    const HistoryType bonus = std::clamp(diff * depth / 8, -CORRHIST_MAX / 4, CORRHIST_MAX / 4);

    PovTables& tables = m_pov_tables[position.stm()];

    tables.pawn[position.pawn_hash() % CORRHIST_SIZE].update(bonus);
    tables.white_nonpawn[position.white_nonpawn_hash() % CORRHIST_SIZE].update(bonus);
    tables.black_nonpawn[position.black_nonpawn_hash() % CORRHIST_SIZE].update(bonus);
    tables.major_pieces[position.major_pieces_hash() % CORRHIST_SIZE].update(bonus);

    auto update_cont = [&](int offset) {
        if (ply >= offset + 1) {
            const PieceMove curr_pmove = td.search_stack[ply - 1].curr_pmove;
            const PieceMove past_pmove = td.search_stack[ply - offset - 1].curr_pmove;

            if (curr_pmove && past_pmove) {
                m_cont_corr[cont_corr_idx(curr_pmove)][cont_corr_idx(past_pmove)].update(bonus);
            }
        }
    };
    update_cont(1);
    update_cont(2);
    update_cont(4);
}

HistoryType CorrectionHistory::correction(const ThreadData& td, Position& position, const int ply) const {
    const PovTables& tables = m_pov_tables[position.stm()];

    int adjustment = pawn_corr_factor() * tables.pawn[position.pawn_hash() % CORRHIST_SIZE];
    adjustment += nonpawn_corr_factor() * tables.white_nonpawn[position.white_nonpawn_hash() % CORRHIST_SIZE];
    adjustment += nonpawn_corr_factor() * tables.black_nonpawn[position.black_nonpawn_hash() % CORRHIST_SIZE];
    adjustment += major_pieces_corr_factor() * tables.major_pieces[position.major_pieces_hash() % CORRHIST_SIZE];

    auto adjust_cont = [&](int offset, int factor) {
        if (ply >= offset + 1) {
            const PieceMove pmove1 = td.search_stack[ply - 1].curr_pmove;
            const PieceMove pmove2 = td.search_stack[ply - offset - 1].curr_pmove;
            if (pmove1 && pmove2) {
                adjustment += factor * m_cont_corr[cont_corr_idx(pmove1)][cont_corr_idx(pmove2)];
            }
        }
    };
    adjust_cont(1, cont_corr_1ply_factor());
    adjust_cont(2, cont_corr_2ply_factor());
    adjust_cont(4, cont_corr_4ply_factor());

    return adjustment / CORRHIST_GRAIN;
}

} // namespace minke
