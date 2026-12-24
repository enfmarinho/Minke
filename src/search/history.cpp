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

#include "search/history.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>

#include "core/move.h"
#include "core/position.h"
#include "core/types.h"
#include "search/search.h"
#include "uci/tune.h"

namespace minke {
using namespace minke::tunable;

static inline HistoryType calculate_score(const int depth, const int bonus_mult, const int bonus_offset,
                                          const int bonus_max) {
    return std::min(depth * bonus_mult + bonus_offset, bonus_max);
}

static inline size_t piece_to_idx(const PieceMove &pmove) {
    return (static_cast<size_t>(pmove.piece) << 6) | static_cast<size_t>(pmove.move.to());
};

void History::reset() {
    std::memset(m_noisy_history, 0, sizeof(m_noisy_history));
    std::memset(m_quiet_history, 0, sizeof(m_quiet_history));
    std::memset(m_continuation_history, 0, sizeof(m_continuation_history));
    std::memset(m_pawn_history, 0, sizeof(m_pawn_history));

    for (auto &moves : m_killer_moves) {
        moves = Move::none();
    }
};

void History::age() {
    for (int c = WHITE; c <= BLACK; ++c) {
        for (int from_to = 0; from_to < NO_SQ * NO_SQ; ++from_to) {
            for (int from_t = 0; from_t < 2; ++from_t) {
                for (int to_t = 0; to_t < 2; ++to_t) {
                    m_quiet_history[c][from_to][from_t][to_t].value *= (quiet_history_age_factor() / 1024.0);
                }
            }
        }
    }
}

int History::quiet_score(const ThreadData &td, const Move move, const CounterType ply) const {
    PieceMove pmove = {move, td.position.piece_at(move.from())};
    return quiet_history_score(td.position, move) + continuation_history_score(td, pmove, ply) +
           pawnhist_score(td.position, pmove);
}

void History::update(const ThreadData &td, const Move best_move, int depth, CounterType ply,
                     const PieceMoveList &quiets_tried, const PieceMoveList &tacticals_tried) {
    HistoryType quiet_bonus = calculate_score(depth, hist_bonus_mult(), hist_bonus_offset(), hist_bonus_max());
    HistoryType quiet_penalty = -calculate_score(depth, hist_penalty_mult(), hist_penalty_offset(), hist_penalty_max());
    HistoryType pawnhist_bonus =
        calculate_score(depth, pawnhist_bonus_mult(), pawnhist_bonus_offset(), pawnhist_bonus_max());
    HistoryType pawnhist_penalty =
        -calculate_score(depth, pawnhist_penalty_mult(), pawnhist_penalty_offset(), pawnhist_penalty_max());
    HistoryType cont_bonus = calculate_score(depth, cont_bonus_mult(), cont_bonus_offset(), cont_bonus_max());
    HistoryType cont_penalty = -calculate_score(depth, cont_penalty_mult(), cont_penalty_offset(), cont_penalty_max());
    HistoryType capture_bonus =
        calculate_score(depth, capt_hist_bonus_mult(), capt_hist_bonus_offset(), capt_hist_bonus_max());
    HistoryType capture_penalty =
        -calculate_score(depth, capt_hist_penalty_mult(), capt_hist_penalty_offset(), capt_hist_penalty_max());
    if (best_move.is_quiet()) {
        save_killer(best_move, ply);

        // Increase the score of the move that caused the beta cutoff
        update_quiet_history_score(td.position, best_move, quiet_bonus);
        update_pawn_history(td.position, quiets_tried.back(), pawnhist_bonus);
        update_continuation_history_scores(td, quiets_tried.back(), cont_bonus, ply);

        // Decrease all the quiet moves scores that did not caused a beta cutoff
        for (size_t idx = 0; idx < quiets_tried.size() - 1; ++idx) {
            const PieceMove pmove = quiets_tried[idx];
            update_quiet_history_score(td.position, pmove.move, quiet_penalty);
            update_pawn_history(td.position, pmove, pawnhist_penalty);
            update_continuation_history_scores(td, pmove, cont_penalty, ply);
        }

    } else {
        update_noisy_history_score(td.position, best_move, capture_bonus);
    }

    // Decrease all the noisy moves scores that did not caused a beta cutoff
    for (const auto [move, _] : tacticals_tried) {
        if (move != best_move)
            update_noisy_history_score(td.position, move, capture_penalty);
    }
}

void History::update_noisy_history_score(const Position &position, const Move move, int bonus) {
    Square to = move.to();
    PieceType moved_pt = get_piece_type(position.piece_at(move.from()));
    PieceType captured_pt = get_piece_type(position.piece_at(to));
    if (captured_pt == PIECE_TYPE_NONE)
        captured_pt = PAWN;
    m_noisy_history[position.stm()][moved_pt][to][captured_pt][position.is_threatened(to)].update_score(bonus);
}

void History::update_quiet_history_score(const Position &position, const Move move, int bonus) {
    const bool from_threatened = position.is_threatened(move.from());
    const bool to_threatened = position.is_threatened(move.to());
    m_quiet_history[position.stm()][move.from_and_to()][from_threatened][to_threatened].update_score(bonus);
}

void History::update_pawn_history(const Position &position, const PieceMove pmove, int bonus) {
    m_pawn_history[position.pawn_hash() % PAWNHIST_SIZE][piece_to_idx(pmove)].update_score(bonus);
}

void History::update_continuation_history_scores(const ThreadData &td, const PieceMove pmove, int bonus,
                                                 CounterType ply) {
    const int base = continuation_history_score(td, pmove, ply);
    update_continuation_history_score(td, pmove, bonus, base, ply, 1); // Counter Moves History (1-ply)
    update_continuation_history_score(td, pmove, bonus, base, ply, 2); // Follow Up History (2-ply)
    update_continuation_history_score(td, pmove, bonus, base, ply, 4); // 4-ply
}

void History::update_continuation_history_score(const ThreadData &td, const PieceMove pmove, int bonus, int base,
                                                CounterType ply, int offset) {
    int past_node_idx = ply - offset;
    if (past_node_idx >= 0 && td.search_stack[past_node_idx].curr_pmove) {
        const size_t past_conthist_idx = piece_to_idx(td.search_stack[past_node_idx].curr_pmove);
        const size_t curr_conthist_idx = piece_to_idx(pmove);
        m_continuation_history[past_conthist_idx][curr_conthist_idx].update_with_base(bonus, base);
    }
}

HistoryType History::quiet_history_score(const Position &position, const Move move) const {
    const bool from_threatened = position.is_threatened(move.from());
    const bool to_threatened = position.is_threatened(move.to());
    return m_quiet_history[position.stm()][move.from_and_to()][from_threatened][to_threatened].value;
}

HistoryType History::pawnhist_score(const Position &position, PieceMove pmove) const {
    return m_pawn_history[position.pawn_hash() % PAWNHIST_SIZE][piece_to_idx(pmove)].value;
}

int History::continuation_history_score(const ThreadData &td, const PieceMove pmove, CounterType ply) const {
    int conthist = 0;
    conthist += continuation_history_entry(td, pmove, ply, 1) * conthist_1ply_weight();
    conthist += continuation_history_entry(td, pmove, ply, 2) * conthist_2ply_weight();
    conthist += continuation_history_entry(td, pmove, ply, 4) * conthist_4ply_weight();

    return conthist / 1024;
}

HistoryType History::continuation_history_entry(const ThreadData &td, const PieceMove pmove, CounterType ply,
                                                int offset) const {
    int past_node_idx = ply - offset;
    if (past_node_idx < 0 || !td.search_stack[past_node_idx].curr_pmove)
        return 0;

    const size_t past_conthist_idx = piece_to_idx(td.search_stack[past_node_idx].curr_pmove);
    const size_t curr_conthist_idx = piece_to_idx(pmove);
    return m_continuation_history[past_conthist_idx][curr_conthist_idx].value;
}

} // namespace minke
