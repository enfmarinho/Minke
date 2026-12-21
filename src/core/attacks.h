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
#include <cassert>
#include <cstdint>

#include "core/bitboard.h"
#include "core/types.h"

namespace minke::attacks {

alignas(64) extern Bitboard bishop_mask_table[64];
alignas(64) extern Bitboard rook_mask_table[64];

alignas(64) extern int bishop_shifts[64];
alignas(64) extern int rook_shifts[64];

alignas(64) extern uint64_t bishop_magic_numbers[64];
alignas(64) extern uint64_t rook_magic_numbers[64];

alignas(64) extern Bitboard bishop_attack_table[64][512];
alignas(64) extern Bitboard rook_attack_table[64][4096];

constexpr inline Bitboard generate_pawn_attacks(Square sq, Color color) {
    Bitboard attacks;
    Bitboard board(sq);

    if (color == WHITE) {
        attacks |= board.shift_north_west();
        attacks |= board.shift_north_east();
    } else {
        assert(color == BLACK);
        attacks |= board.shift_south_west();
        attacks |= board.shift_south_east();
    }

    return attacks;
}

constexpr inline Bitboard generate_knight_attacks(Square sq) {
    Bitboard attacks;
    Bitboard board(sq);

    attacks |= board.shift_double_north_west();
    attacks |= board.shift_double_north_east();
    attacks |= board.shift_double_south_west();
    attacks |= board.shift_double_south_east();
    attacks |= board.shift_double_west_south();
    attacks |= board.shift_double_west_north();
    attacks |= board.shift_double_east_south();
    attacks |= board.shift_double_east_north();

    return attacks;
}

constexpr inline Bitboard generate_king_attacks(Square sq) {
    Bitboard attacks;
    Bitboard board(sq);

    attacks |= board.shift_north();
    attacks |= board.shift_south();
    attacks |= board.shift_west();
    attacks |= board.shift_east();
    attacks |= board.shift_north_west();
    attacks |= board.shift_north_east();
    attacks |= board.shift_south_west();
    attacks |= board.shift_south_east();

    return attacks;
}

constexpr inline void ray_attack_mask(Bitboard& attack_mask, Square sq, const Bitboard& blockers, auto shift_fn) {
    for (Bitboard b = shift_fn(Bitboard(sq)); b; b = shift_fn(b)) {
        attack_mask |= b;
        if (b & blockers)
            break;
    }
}

constexpr inline Bitboard generate_bishop_attacks(Square sq, const Bitboard& blockers) {
    Bitboard attack_mask;

    ray_attack_mask(attack_mask, sq, blockers, [](Bitboard b) { return b.shift_north_west(); });
    ray_attack_mask(attack_mask, sq, blockers, [](Bitboard b) { return b.shift_north_east(); });
    ray_attack_mask(attack_mask, sq, blockers, [](Bitboard b) { return b.shift_south_west(); });
    ray_attack_mask(attack_mask, sq, blockers, [](Bitboard b) { return b.shift_south_east(); });

    return attack_mask;
}

constexpr inline Bitboard generate_rook_attacks(Square sq, const Bitboard& blockers) {
    Bitboard attack_mask;

    ray_attack_mask(attack_mask, sq, blockers, [](Bitboard b) { return b.shift_north(); });
    ray_attack_mask(attack_mask, sq, blockers, [](Bitboard b) { return b.shift_south(); });
    ray_attack_mask(attack_mask, sq, blockers, [](Bitboard b) { return b.shift_west(); });
    ray_attack_mask(attack_mask, sq, blockers, [](Bitboard b) { return b.shift_east(); });

    return attack_mask;
}

alignas(64) inline constexpr auto pawn_attack_table = [] {
    std::array<std::array<Bitboard, 64>, 2> table{};

    for (int sqi = a1; sqi <= h8; ++sqi) {
        const Square sq = static_cast<Square>(sqi);
        table[WHITE][sq] = generate_pawn_attacks(sq, WHITE);
        table[BLACK][sq] = generate_pawn_attacks(sq, BLACK);
    }

    return table;
}();

alignas(64) inline constexpr auto knight_attack_table = [] {
    std::array<Bitboard, 64> table{};

    for (int sqi = a1; sqi <= h8; ++sqi) {
        table[sqi] = generate_knight_attacks(static_cast<Square>(sqi));
    }

    return table;
}();

alignas(64) inline constexpr auto king_attack_table = [] {
    std::array<Bitboard, 64> table{};

    for (int sqi = a1; sqi <= h8; ++sqi) {
        table[sqi] = generate_king_attacks(static_cast<Square>(sqi));
    }

    return table;
}();

alignas(64) inline constexpr auto bishop_pseudo_attack_table = [] {
    std::array<Bitboard, 64> table{};

    for (int sqi = a1; sqi <= h8; ++sqi) {
        table[sqi] = generate_bishop_attacks(static_cast<Square>(sqi), {});
    }

    return table;
}();

alignas(64) inline constexpr auto rook_pseudo_attack_table = [] {
    std::array<Bitboard, 64> table{};

    for (int sqi = a1; sqi <= h8; ++sqi) {
        table[sqi] = generate_rook_attacks(static_cast<Square>(sqi), {});
    }

    return table;
}();

// indexed as [from_sq][to_sq]
alignas(64) extern Bitboard inbetween_mask_table[64][64];
alignas(64) extern Bitboard passing_mask_table[64][64];

// indexed as [sq]
alignas(64) extern Bitboard diagonal_mask_table[64];
alignas(64) extern Bitboard antidiagonal_mask_table[64];

void init();

constexpr inline int attack_index(Bitboard blockers, uint64_t magic, int shift) {
    return (blockers.raw() * magic) >> shift;
}

inline Bitboard inbetween_mask(Square sq1, Square sq2) { return inbetween_mask_table[sq1][sq2]; }

inline Bitboard passing_mask(Square sq1, Square sq2) { return passing_mask_table[sq1][sq2]; }

inline Bitboard diagonal_mask(Square sq) { return diagonal_mask_table[sq]; }

inline Bitboard antidiagonal_mask(Square sq) { return antidiagonal_mask_table[sq]; }

constexpr inline Bitboard pawn_attack(Color side, Square sq) { return pawn_attack_table[side][sq]; }

constexpr inline Bitboard knight_attack(Square sq) { return knight_attack_table[sq]; }

inline Bitboard bishop_attack(Square sq, const Bitboard& occupancy) {
    return bishop_attack_table[sq][attack_index(occupancy & bishop_mask_table[sq], bishop_magic_numbers[sq],
                                                bishop_shifts[sq])];
}

inline Bitboard rook_attack(Square sq, const Bitboard& occupancy) {
    return rook_attack_table[sq]
                            [attack_index(occupancy & rook_mask_table[sq], rook_magic_numbers[sq], rook_shifts[sq])];
}

inline Bitboard queen_attack(Square sq, const Bitboard& occupancy) {
    return rook_attack(sq, occupancy) | bishop_attack(sq, occupancy);
}

constexpr inline Bitboard king_attack(Square sq) { return king_attack_table[sq]; }

constexpr inline Bitboard piece_attack(PieceType piece_type, Square sq, const Bitboard& occupancy = {}) {
    assert(piece_type >= KNIGHT && piece_type <= KING);

    switch (piece_type) {
        case KNIGHT:
            return knight_attack_table[sq];
        case BISHOP:
            return !occupancy ? bishop_pseudo_attack_table[sq] : bishop_attack(sq, occupancy);
        case ROOK:
            return !occupancy ? rook_pseudo_attack_table[sq] : rook_attack(sq, occupancy);
        case QUEEN:
            return !occupancy ? (bishop_pseudo_attack_table[sq] | rook_pseudo_attack_table[sq])
                              : queen_attack(sq, occupancy);
        case KING:
            return king_attack_table[sq];
        default:
            __builtin_unreachable();
    }
}

inline Bitboard piece_attack(Piece piece, Square sq, const Bitboard& occupancy = {}) {
    const PieceType pt = get_piece_type(piece);
    if (pt == PAWN) {
        return pawn_attack(get_color(piece), sq);
    }
    return piece_attack(pt, sq, occupancy);
}

inline Bitboard attackers(Square sq, Bitboard occupancy, Bitboard white_pawns, Bitboard black_pawns, Bitboard knights,
                          Bitboard bishop_queens, Bitboard rook_queens, Bitboard kings) {
    Bitboard result;
    result |= pawn_attack(WHITE, sq) & black_pawns;
    result |= pawn_attack(BLACK, sq) & white_pawns;
    result |= knight_attack(sq) & knights;
    result |= bishop_attack(sq, occupancy) & bishop_queens;
    result |= rook_attack(sq, occupancy) & rook_queens;
    result |= king_attack(sq) & kings;
    return result;
}

template <typename Board>
inline Bitboard attackers(const Board &board, Square sq, Bitboard occupancy) {
    return attackers(sq, occupancy, board.piece_bb(PAWN, WHITE), board.piece_bb(PAWN, BLACK), board.piece_bb(KNIGHT),
                     board.piece_bb(BISHOP) | board.piece_bb(QUEEN), board.piece_bb(ROOK) | board.piece_bb(QUEEN),
                     board.piece_bb(KING));
}

} // namespace minke::attacks
