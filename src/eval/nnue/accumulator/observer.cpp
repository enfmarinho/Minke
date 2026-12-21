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

#include "eval/nnue/accumulator/observer.h"

#include "core/attacks.h"
#include "core/types.h"
#include "eval/nnue/accumulator/threats.h"
#include "utils/utils.h"

namespace minke::nnue::accumulator {

namespace {

struct MailboxWrapper {
    const Position& pos;
    const Square from;
    const Square to;
    const Piece piece;

    Piece piece_at(Square sq) const {
        if (sq == from) {
            return piece;
        }
        if (sq == to) {
            return PIECE_NONE;
        }
        return pos.piece_at(sq);
    }
};

Square first_occupied(Square sq, int df, int dr, Bitboard occ) {
    int file = get_file(sq) + df;
    int rank = get_rank(sq) + dr;

    while (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
        const Square sq = get_square(file, rank);
        if (occ.is_set(sq)) {
            return sq;
        }

        file += df;
        rank += dr;
    }
    return NO_SQ;
}

template <bool add>
void push_threats(UpdateContext& ctx, ThreatDelta delta, Bitboard occ) {
    const bool white_active = Threats::is_active(delta, occ, WHITE, ctx.king_sqs[WHITE]);
    const bool black_active = Threats::is_active(delta, occ, BLACK, ctx.king_sqs[BLACK]);
    if (!white_active && !black_active) {
        return;
    }

    if constexpr (add) {
        ctx.threats_added.push(delta);
    } else {
        ctx.threats_removed.push(delta);
    }
}

template <typename Board, bool add>
void collect_incoming(UpdateContext& ctx, const Board& board, Piece piece, Square sq, Bitboard occ) {
    Bitboard others = occ;
    others.unset_sq(sq);
    while (others) {
        const Square from = others.poplsb();
        const ThreatDelta delta{board.piece_at(from), from, piece, sq};
        push_threats<add>(ctx, delta, occ);
    }
}

template <typename Board, bool add>
void collect_outcoming(UpdateContext& ctx, const Board& board, Piece piece, Square sq, Bitboard occ) {
    const PieceType pt = get_piece_type(piece);
    const Bitboard attacks =
        (pt == PAWN) ? attacks::pawn_attack(get_color(piece), sq) : attacks::piece_attack(pt, sq, occ);

    Bitboard victims = attacks & occ;
    victims.unset_sq(sq);
    while (victims) {
        const Square to = victims.poplsb();
        const ThreatDelta delta{piece, sq, board.piece_at(to), to};
        push_threats<add>(ctx, delta, occ);
    }
}

template <typename Board, bool add>
void collect_discovered(UpdateContext& ctx, const Board& board, Square sq, Bitboard occ, Square skip = NO_SQ) {
    constexpr int DIRS[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
    for (const auto& dir : DIRS) {
        const Square a = first_occupied(sq, dir[0], dir[1], occ);
        const Square b = first_occupied(sq, -dir[0], -dir[1], occ);
        if (a == NO_SQ || b == NO_SQ || a == skip || b == skip) {
            continue;
        }
        const ThreatDelta ab{board.piece_at(a), a, board.piece_at(b), b};
        const ThreatDelta ba{board.piece_at(b), b, board.piece_at(a), a};
        push_threats<add>(ctx, ab, occ);
        push_threats<add>(ctx, ba, occ);
    }
}

} // namespace

void BoardObserver::cache_king_sqs(const Position& pos) {
    if (pos.piece_bb(WHITE_KING)) {
        m_context.king_sqs[WHITE] = pos.king_sq(WHITE);
    }
    if (pos.piece_bb(BLACK_KING)) {
        m_context.king_sqs[BLACK] = pos.king_sq(BLACK);
    }
}

template <bool add>
void BoardObserver::collect_change(const Position& pos, Piece piece, Square sq) {
    const Bitboard occ = pos.occ_bb();
    const Bitboard old_occ = [&]() {
        Bitboard old_occ = occ;
        if constexpr (add) {
            old_occ.unset_sq(sq);
        }
        return old_occ;
    }();

    collect_incoming<Position, add>(m_context, pos, piece, sq, occ);
    collect_outcoming<Position, add>(m_context, pos, piece, sq, occ);
    collect_discovered<Position, !add>(m_context, pos, sq, old_occ);
}
template void BoardObserver::collect_change<true>(const Position& pos, Piece piece, Square sq);
template void BoardObserver::collect_change<false>(const Position& pos, Piece piece, Square sq);

void BoardObserver::collect_move(const Position& pos, Piece old_piece, Piece new_piece, Square from, Square to) {
    const Bitboard new_occ = pos.occ_bb();
    const Bitboard old_occ = [&]() {
        Bitboard occ = new_occ;
        occ.set_sq(from);
        occ.unset_sq(to);
        return occ;
    }();

    MailboxWrapper old_board{pos, from, to, old_piece};

    // remove this piece old incoming and outgoing attacks
    collect_incoming<MailboxWrapper, false>(m_context, old_board, old_piece, from, old_occ);
    collect_outcoming<MailboxWrapper, false>(m_context, old_board, old_piece, from, old_occ);

    // add discovered attacks, excluding the moved piece at `to` (already handled)
    collect_discovered<Position, true>(m_context, pos, from, new_occ, to);

    // remove covered attacks, excluding the moved piece at `from` (already handled)
    collect_discovered<MailboxWrapper, false>(m_context, old_board, to, old_occ, from);

    // add this piece new incoming and outgoing attacks
    collect_incoming<Position, true>(m_context, pos, new_piece, to, new_occ);
    collect_outcoming<Position, true>(m_context, pos, new_piece, to, new_occ);
}

void BoardObserver::collect_mutate(const Position& pos, Piece old_piece, Piece new_piece, Square sq) {
    const Bitboard occ = pos.occ_bb();

    collect_incoming<Position, false>(m_context, pos, old_piece, sq, occ);
    collect_outcoming<Position, false>(m_context, pos, old_piece, sq, occ);

    collect_incoming<Position, true>(m_context, pos, new_piece, sq, occ);
    collect_outcoming<Position, true>(m_context, pos, new_piece, sq, occ);
}

} // namespace minke::nnue::accumulator
