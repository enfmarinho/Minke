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

    Bitboard piece_bb(Piece p) const {
        Bitboard bb = pos.piece_bb(p);
        if (pos.piece_at(to) == p) {
            bb.unset_sq(to);
        }
        if (piece == p) {
            bb.set_sq(from);
        }
        return bb;
    }

    Bitboard piece_bb(PieceType pt, Color c) const { return piece_bb(get_piece(pt, c)); }

    Bitboard piece_bb(PieceType pt) const { return piece_bb(pt, WHITE) | piece_bb(pt, BLACK); }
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
void push_threat(UpdateContext& ctx, ThreatDelta delta) {
    if constexpr (add) {
        ctx.threats_added.push(delta);
    } else {
        ctx.threats_removed.push(delta);
    }
}

template <typename Board>
void append_pawn_pairs_with(const Board& board, Color color, Square sq,
                            StaticVector<PawnPairDelta, MAX_PAWN_PAIR_FEATURES>& out) {
    Bitboard partners = pawn_pair_mask(sq) & board.piece_bb(PAWN);
    partners.unset_sq(sq);

    const Bitboard white_pawns = board.piece_bb(WHITE_PAWN);
    while (partners) {
        const Square paired_sq = partners.poplsb();
        const Color paired_color = (white_pawns.is_set(paired_sq) ? WHITE : BLACK);
        out.push(PawnPairDelta{color, sq, paired_color, paired_sq});
    }
}

template <typename Board, bool add>
void collect_pawn_pairs(UpdateContext& ctx, const Board& board, Piece piece, Square sq) {
    if (get_piece_type(piece) != PAWN) {
        return;
    }

    if constexpr (add) {
        append_pawn_pairs_with(board, get_color(piece), sq, ctx.pawn_pairs_added);
    } else {
        append_pawn_pairs_with(board, get_color(piece), sq, ctx.pawn_pairs_removed);
    }
}

template <typename Board, bool add>
void collect_incoming(UpdateContext& ctx, const Board& board, Piece piece, Square sq, Bitboard occ) {
    if (get_piece_type(piece) == KING) {
        return;
    }

    Bitboard attackers = attacks::attackers(board, sq, occ);
    while (attackers) {
        const Square from = attackers.poplsb();
        const Piece attacker = board.piece_at(from);
        if (!Threats::valid_target(attacker, piece)) {
            continue;
        }
        push_threat<add>(ctx, {attacker, from, piece, sq});
    }
}

template <typename Board, bool add>
void collect_outcoming(UpdateContext& ctx, const Board& board, Piece piece, Square sq, Bitboard occ) {
    const PieceType pt = get_piece_type(piece);
    if (pt == KING) {
        return;
    }

    const Bitboard attacks = attacks::piece_attack(piece, sq, occ);

    Bitboard victims = attacks & occ;
    victims.unset_sq(sq);
    while (victims) {
        const Square to = victims.poplsb();
        const Piece victim = board.piece_at(to);
        if (!Threats::valid_target(piece, victim)) {
            continue;
        }
        push_threat<add>(ctx, {piece, sq, victim, to});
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

        const Piece piece_a = board.piece_at(a);
        const Piece piece_b = board.piece_at(b);
        if (Threats::valid_target(piece_a, piece_b) && attacks::piece_attack(piece_a, a, occ).is_set(b)) {
            push_threat<add>(ctx, {piece_a, a, piece_b, b});
        }
        if (Threats::valid_target(piece_b, piece_a) && attacks::piece_attack(piece_b, b, occ).is_set(a)) {
            push_threat<add>(ctx, {piece_b, b, piece_a, a});
        }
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
    collect_pawn_pairs<Position, add>(m_context, pos, piece, sq);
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

    collect_pawn_pairs<MailboxWrapper, false>(m_context, old_board, old_piece, from);
    collect_pawn_pairs<Position, true>(m_context, pos, new_piece, to);
}

void BoardObserver::collect_mutate(const Position& pos, Piece old_piece, Piece new_piece, Square sq) {
    const Bitboard occ = pos.occ_bb();

    collect_incoming<Position, false>(m_context, pos, old_piece, sq, occ);
    collect_outcoming<Position, false>(m_context, pos, old_piece, sq, occ);

    collect_incoming<Position, true>(m_context, pos, new_piece, sq, occ);
    collect_outcoming<Position, true>(m_context, pos, new_piece, sq, occ);

    collect_pawn_pairs<Position, false>(m_context, pos, old_piece, sq);
    collect_pawn_pairs<Position, true>(m_context, pos, new_piece, sq);
}

} // namespace minke::nnue::accumulator
