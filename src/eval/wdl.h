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

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/types.h"

namespace minke {

namespace detail {

inline std::pair<double, double> wdl_params(int material_count) {
    constexpr double as[] = {-482.98789878, 1228.18598739, -1190.55386470, 980.39220014};
    constexpr double bs[] = {0.77281974, 68.03605655, -80.15019039, 154.92569438};

    double m = std::clamp(material_count, 17, 78) / 58.0;
    double a = (((as[0] * m + as[1]) * m + as[2]) * m) + as[3];
    double b = (((bs[0] * m + bs[1]) * m + bs[2]) * m) + bs[3];

    return {a, b};
}

} // namespace detail

inline ScoreType win_rate_model(ScoreType score, int material_count) {
    const auto [a, b] = detail::wdl_params(material_count);
    return std::round(1000.0 / (1.0 + std::exp((a - static_cast<double>(score)) / b)));
}

inline ScoreType normalize_score(ScoreType score, int material_count) {
    if (score == 0 || std::abs(score) > MATE_FOUND) {
        return score;
    }

    auto [a, b] = detail::wdl_params(material_count);

    return std::round(static_cast<double>(score) * 100.0 / a);
}

} // namespace minke
