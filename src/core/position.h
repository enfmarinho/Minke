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

#include <cassert>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>

#include "core/bitboard.h"
#include "core/move.h"
#include "types.h"

namespace minke {

struct BoardState {
    Piece captured;
    int fifty_move_ply;
    int ply_from_null;
    uint8_t castling_rights;
    Square en_passant;
    Bitboard checkers;
    Bitboard pins;
    Bitboard castle_rooks;
    Bitboard threats;

    HashType position_hash;
    HashType pawn_hash;
    HashType white_non_pawn_hash;
    HashType black_non_pawn_hash;
    HashType major_pieces_hash;

    void reset() {
        checkers = 0;
        pins = 0;
        captured = PIECE_NONE;
        fifty_move_ply = 0;
        ply_from_null = 0;
        castling_rights = NO_CASTLING;
        en_passant = NO_SQ;
        castle_rooks = 0;
        threats = 0;

        position_hash = 0ull;
        pawn_hash = 0ull;
        white_non_pawn_hash = 0ull;
        black_non_pawn_hash = 0ull;
        major_pieces_hash = 0ull;
    }
};

class Position {
  public:
    Position() = default;
    ~Position() = default;

    bool set_fen(const std::string& fen);
    std::string get_fen() const;

    void reset();
    inline void chess960(bool c) { m_chess960 = c; }

    void make_move(Move move);
    template <typename BoardObserver>
    void make_move(Move move, BoardObserver observer);
    void unmake_move(Move move);

    void make_null_move();
    void unmake_null_move();

    /// only meant for TT prefetching since it ignores castling rights changes, promotions and ep sqs
    HashType estimated_key_after(Move move) const;

    inline bool in_check() const { return m_curr_state.checkers != Bitboard::EMPTY; }
    inline bool is_threatened(Square sq) const { return m_curr_state.threats.is_set(sq); }
    inline Bitboard threats_bb() const { return m_curr_state.threats; }
    bool is_attacked(Square sq) const;
    bool is_legal(Move move);
    bool is_pseudo_legal(Move move) const;
    Bitboard attackers(Square sq) const;

    inline bool last_was_null() const { return m_curr_state.ply_from_null == 0; }
    inline bool has_non_pawns() const {
        return piece_bb(KNIGHT) || piece_bb(BISHOP) || piece_bb(ROOK) || piece_bb(QUEEN);
    }
    bool has_upcoming_repetition(int ply) const;
    inline bool is_draw(const std::span<HashType>& position_hashes) const {
        return insufficient_material() || repetition(position_hashes) || is_fifty_move_draw();
    }

    std::string move_to_uci(Move move) const;
    void print() const;

    inline Bitboard occ_bb() const { return m_occupancies[WHITE] | m_occupancies[BLACK]; }
    inline Bitboard occ_bb(Color color) const {
        assert(color == WHITE || color == BLACK);
        return m_occupancies[color];
    }
    inline Bitboard piece_bb(Piece piece) const {
        assert(piece >= WHITE_PAWN && piece <= BLACK_KING);
        return m_pieces[piece];
    }
    inline Bitboard piece_bb(PieceType piece_type, Color color) const {
        return piece_bb(static_cast<Piece>(piece_type + color * COLOR_OFFSET));
    }
    inline Bitboard piece_bb(PieceType piece_type) const {
        return m_pieces[piece_type] | m_pieces[piece_type + COLOR_OFFSET];
    }
    inline Square king_sq(Color color) const { return m_pieces[KING + color * COLOR_OFFSET].lsb(); }
    inline uint8_t castling_rights() const { return m_curr_state.castling_rights; }
    inline Color stm() const { return m_stm; }
    inline Color nstm() const { return static_cast<Color>(m_stm ^ 1); }
    inline Square ep_sq() const { return m_curr_state.en_passant; }
    inline HashType hash() const { return board_state().position_hash; }
    inline HashType pawn_hash() const { return board_state().pawn_hash; }
    inline HashType white_nonpawn_hash() const { return board_state().white_non_pawn_hash; }
    inline HashType black_nonpawn_hash() const { return board_state().black_non_pawn_hash; }
    inline HashType major_pieces_hash() const { return board_state().major_pieces_hash; }
    inline int game_ply() const { return m_game_clock_ply; }
    inline int halfmove_clock() const { return m_curr_state.fifty_move_ply; }
    int material_count() const;
    inline int piece_count(Piece piece) const { return piece_bb(piece).popcount(); }
    inline int piece_count(PieceType piece_type) const {
        return (m_pieces[piece_type] | m_pieces[piece_type + COLOR_OFFSET]).popcount();
    }
    inline int piece_count() const { return occ_bb().popcount(); }
    inline Piece piece_at(Square sq) const { return m_board[sq]; }
    inline int history_ply() const { return m_history_ply; }
    inline BoardState board_state() const { return m_curr_state; };
    inline Bitboard checkers_bb() const { return m_curr_state.checkers; }
    inline Bitboard pins_bb() const { return m_curr_state.pins; }
    inline Bitboard castle_rooks_bb() const { return m_curr_state.castle_rooks; }
    inline void reset_history() { m_history_ply = 0; }

    // if there is more that 100 positions in the game history stacks, clean up the first ones by shift the array
    void update_game_history() {
        if (m_history_ply <= 100) // nothing to do
            return;

        memmove(m_history_stack, m_history_stack + m_history_ply - 100, sizeof(BoardState) * 100);

        m_history_ply = 100;
    }

    std::pair<Square, Square> castling_to_sqs(Square king_from, Square rook_from) const;

  private:
    struct NullBoardObserver {
        void on_king_being_moved(Square from, Square to, Color c) {}
        void on_piece_add(const Position& pos, Piece piece, Square sq) {}
        void on_piece_remove(const Position& pos, Piece piece, Square sq) {}
        void on_piece_move(const Position& pos, Piece piece, Square from, Square to) {}
        void on_piece_mutate(const Position& pos, Piece old_piece, Piece new_piece, Square sq) {}
        void on_piece_promotion(const Position& pos, Piece old_piece, Piece new_piece, Square from, Square to) {}

        void finalize(Square white_king_sq, Square black_king_sq) {}
    };

    template <bool HASH = true>
    void add_piece(Piece p, Square sq);
    template <bool HASH = true>
    void remove_piece(Piece p, Square sq);
    template <bool HASH = true>
    void move_piece(Piece p, Square from, Square to);

    template <typename BoardObserver>
    void make_regular(Move move, BoardObserver observer);
    template <typename BoardObserver>
    void make_capture(Move move, BoardObserver observer);
    template <typename BoardObserver>
    void make_castle(Move move, BoardObserver observer);
    template <typename BoardObserver>
    void make_promotion(Move move, BoardObserver observer);
    template <typename BoardObserver>
    void make_en_passant(Move move, BoardObserver observer);

    void update_castling_rights(Move move);
    void calculate_aux_bbs();
    void calculate_threats_bb();
    void calculate_hashes();

    bool insufficient_material() const;
    bool repetition(const std::span<HashType>& position_hashes) const;
    bool is_fifty_move_draw() const;

    bool pawn_pseudo_legal(Square from, Square to, Move move) const;
    bool castling_pseudo_legal(Square from, Square to, PieceType moved_piece_type) const;

    void hash_piece_key(Piece p, Square sq);
    void hash_castle_key();
    void hash_ep_key();
    void hash_side_key();

    inline void change_side() { m_stm = static_cast<Color>(m_stm ^ 1); }
    inline BoardState& board_state() { return m_curr_state; };

    Piece m_board[64];
    Bitboard m_occupancies[2];
    Bitboard m_pieces[12];

    Color m_stm;
    int m_game_clock_ply;

    int m_history_ply;
    BoardState m_curr_state;
    BoardState m_history_stack[MAX_PLY];

    bool m_chess960{false};
};

} // namespace minke
