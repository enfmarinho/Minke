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

#include "eval/nnue/accumulator/state.h"

#include "core/types.h"

namespace minke::nnue::accumulator {

State::State() {
    m_context = UpdateContext();

    m_psq_updated[WHITE] = false;
    m_psq_updated[BLACK] = false;

    m_threats_updated[WHITE] = false;
    m_threats_updated[BLACK] = false;
}

State::State(const Psq& white_pov_acc, const Psq& black_pov_acc) {
    m_psq_accs[WHITE] = white_pov_acc;
    m_psq_accs[BLACK] = black_pov_acc;

    m_psq_updated[WHITE] = true;
    m_psq_updated[BLACK] = true;

    m_threats_updated[WHITE] = false;
    m_threats_updated[BLACK] = false;
}

void State::update_psq(const Psq& prev_perspective_acc, Color pov) {
    if (m_psq_updated[pov])
        return;

    const Square king_sq = m_context.king_sqs[pov];
    const size_t add_size = m_context.add.size();
    const size_t sub_size = m_context.sub.size();
    // clang-format off
    if (add_size == 1 && sub_size == 1) {
        m_psq_accs[pov].add_sub(prev_perspective_acc,
                                          Psq::feature_idx(m_context.add[0], king_sq, pov),
                                          Psq::feature_idx(m_context.sub[0], king_sq, pov));
    } else if (add_size == 1 && sub_size == 2) {
        m_psq_accs[pov].add_sub2(prev_perspective_acc,
                                          Psq::feature_idx(m_context.add[0], king_sq, pov),
                                          Psq::feature_idx(m_context.sub[0], king_sq, pov),
                                          Psq::feature_idx(m_context.sub[1], king_sq, pov));
    } else if (add_size == 2 && sub_size == 2) {
        m_psq_accs[pov].add2_sub2(prev_perspective_acc,
                                          Psq::feature_idx(m_context.add[0], king_sq, pov),
                                          Psq::feature_idx(m_context.add[1], king_sq, pov),
                                          Psq::feature_idx(m_context.sub[0], king_sq, pov),
                                          Psq::feature_idx(m_context.sub[1], king_sq, pov));
    } else {
        __builtin_unreachable();
    }
    // clang-format on

    m_psq_updated[pov] = true;
}

void State::refresh_psq(const Psq& acc, Color pov) {
    m_psq_accs[pov] = acc;
    m_psq_updated[pov] = true;
}

bool State::psq_updated(Color pov) const { return m_psq_updated[pov]; }

bool State::psq_needs_refresh(Color pov) const { return m_context.psq_needs_refresh[pov]; };

const Psq& State::psq_pov(Color pov) const { return m_psq_accs[pov]; }

void State::update_threats(const Threats& prev_pov_acc, Color pov) {
    if (m_threats_updated[pov]) {
        return;
    }

    const Square king_sq = m_context.king_sqs[pov];
    m_threats_accs[pov].apply(prev_pov_acc, m_context.threats_added, m_context.threats_removed,
                              m_context.pawn_pairs_added, m_context.pawn_pairs_removed, pov, king_sq);

    m_threats_updated[pov] = true;
}

void State::refresh_threats(const Threats& acc, Color pov) {
    if (m_threats_updated[pov]) {
        return;
    }

    m_threats_accs[pov] = acc;
    m_threats_updated[pov] = true;
}

bool State::threats_updated(Color pov) const { return m_threats_updated[pov]; }

bool State::threats_needs_refresh(Color pov) const { return m_context.threats_needs_refresh[pov]; }

const Threats& State::threats_pov(Color pov) const { return m_threats_accs[pov]; }

BoardObserver State::observer() { return BoardObserver{m_context}; }

} // namespace minke::nnue::accumulator
