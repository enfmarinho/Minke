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
#include "eval/nnue/accumulator/observer.h"
#include "eval/nnue/accumulator/psq.h"
#include "eval/nnue/accumulator/threats.h"

namespace minke::nnue::accumulator {

class alignas(64) State {
  public:
    State();
    State(const Psq& white_pov_acc, const Psq& black_pov_acc);
    ~State() = default;

    void update_psq(const Psq& prev_pov_acc, Color pov);
    void refresh_psq(const Psq& acc, Color pov);
    bool psq_updated(Color pov) const;
    bool psq_needs_refresh(Color pov) const;
    const Psq& psq_pov(Color pov) const;

    void update_threats(const Threats& prev_pov_acc, Color pov, Square king_sq);
    void refresh_threats(const Threats& acc, Color pov);
    bool threats_updated(Color pov) const;
    bool threats_needs_refresh(Color pov) const;
    const Threats& threats_pov(Color pov) const;

    BoardObserver observer();

  private:
    alignas(64) std::array<Psq, 2> m_psq_accs;
    alignas(64) std::array<Threats, 2> m_threats_accs;
    UpdateContext m_context;

    std::array<bool, 2> m_psq_updated;
    std::array<bool, 2> m_threats_updated;
};

} // namespace minke::nnue::accumulator
