#include "pegboards/runtime/pegboards_runtime.h"

#include <stdio.h>
#include <string.h>


static const unsigned char B01_RECORD[] = {
    0x01u, 0x00u, 0x04u, 0x03u, 0x03u, 0x01u, 0x0Cu, 0x0Bu,
    0x00u, 0x5Au, 0x03u, 0xE8u, 0xFFu, 0xF0u, 0xEFu, 0xF0u
};

static const unsigned char N01_RECORD[] = {
    0x01u, 0x01u, 0x06u, 0x06u, 0x0Cu, 0x01u, 0x24u, 0x11u,
    0x00u, 0xF0u, 0x07u, 0xD0u, 0xFFu, 0xFFu, 0xFFu, 0xFFu,
    0xF0u, 0xA9u, 0x5Au, 0x91u, 0xA9u, 0x50u
};

static const unsigned char E01_RECORD[] = {
    0x01u, 0x02u, 0x06u, 0x06u, 0x07u, 0x01u, 0x15u, 0x14u,
    0x01u, 0xE0u, 0x0Fu, 0xA0u, 0x83u, 0x0Eu, 0x3Cu, 0xFBu,
    0xF0u, 0x03u, 0x0Eu, 0x3Cu, 0xFBu, 0xF0u
};

static int failures = 0;


static void check(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}


static void test_decode_records(void)
{
    PBBoard board;

    check(pb_board_decode(&board, B01_RECORD, sizeof(B01_RECORD)) == PB_RESULT_OK,
          "B01 decodes");
    check(board.width == 4u && board.height == 3u, "B01 dimensions");
    check(board.hole_count == 12u && board.initial_peg_count == 11u,
          "B01 counts");
    check(board.par_seconds == 90u && board.base_points == 1000u,
          "B01 metadata uses big-endian values");

    check(pb_board_decode(&board, N01_RECORD, sizeof(N01_RECORD)) == PB_RESULT_OK,
          "N01 decodes");
    check(board.direction_mask == (PB_AXIS_DIAGONAL_DOWN | PB_AXIS_DIAGONAL_UP),
          "N01 diagonal axes");

    check(pb_board_decode(&board, E01_RECORD, sizeof(E01_RECORD)) == PB_RESULT_OK,
          "E01 decodes");
    check(board.hole_count == 21u && board.initial_peg_count == 20u,
          "E01 counts");
}


static void test_decode_rejects_malformed_records(void)
{
    PBBoard board;
    unsigned char changed[sizeof(B01_RECORD)];

    check(pb_board_decode(NULL, B01_RECORD, sizeof(B01_RECORD))
              == PB_RESULT_NULL_ARGUMENT,
          "null board is rejected");
    check(pb_board_decode(&board, B01_RECORD, sizeof(B01_RECORD) - 1u)
              == PB_RESULT_RECORD_SIZE,
          "short record is rejected");

    memcpy(changed, B01_RECORD, sizeof(changed));
    changed[4] = 0u;
    check(pb_board_decode(&board, changed, sizeof(changed))
              == PB_RESULT_RECORD_VALUE,
          "empty direction mask is rejected");

    memcpy(changed, B01_RECORD, sizeof(changed));
    changed[15] = (unsigned char)(changed[15] | 0x01u);
    check(pb_board_decode(&board, changed, sizeof(changed))
              == PB_RESULT_RECORD_VALUE,
          "nonzero unused plane bits are rejected");
}


static void test_b01_initial_moves_and_application(void)
{
    PBBoard board;
    PBState state;
    PBState unchanged;

    check(pb_board_decode(&board, B01_RECORD, sizeof(B01_RECORD)) == PB_RESULT_OK,
          "B01 decodes for move test");
    pb_state_init(&state, &board);

    check(state.peg_count == 11u, "B01 state starts with eleven pegs");
    check(pb_count_legal_moves(&board, &state) == 2u,
          "B01 starts with two legal moves");
    check(pb_move_is_legal(&board, &state, 1, 0, 1, 0),
          "B01 east opening is legal");
    check(pb_move_is_legal(&board, &state, 3, 2, 0, -1),
          "B01 north opening is legal");
    check(!pb_move_is_legal(&board, &state, 1, 0, 1, 1),
          "B01 diagonal move is disabled");

    unchanged = state;
    check(pb_apply_move(&board, &state, 1, 0, 1, 1) == PB_RESULT_INVALID_MOVE,
          "invalid move is rejected");
    check(memcmp(&state, &unchanged, sizeof(state)) == 0,
          "invalid move does not change state");

    check(pb_apply_move(&board, &state, 1, 0, 1, 0) == PB_RESULT_OK,
          "legal move is applied");
    check(state.peg_count == 10u, "legal move removes one peg");
    check(!pb_state_has_peg(&board, &state, 1, 0), "source is empty");
    check(!pb_state_has_peg(&board, &state, 2, 0), "jumped peg is removed");
    check(pb_state_has_peg(&board, &state, 3, 0), "destination is occupied");
    check(!pb_state_is_solved(&state), "ten pegs is not solved");
}


static void test_solved_and_stuck_states(void)
{
    PBBoard board;
    PBState state;

    check(pb_board_decode(&board, B01_RECORD, sizeof(B01_RECORD)) == PB_RESULT_OK,
          "B01 decodes for end-state test");
    memset(&state, 0, sizeof(state));
    state.pegs[0] = 0x80u;
    state.peg_count = 1u;
    check(pb_state_is_solved(&state), "one peg is solved");
    check(!pb_state_is_stuck(&board, &state), "solved is not stuck");

    memset(&state, 0, sizeof(state));
    state.pegs[0] = 0x90u;
    state.peg_count = 2u;
    check(!pb_state_is_solved(&state), "two pegs is not solved");
    check(pb_state_is_stuck(&board, &state), "two isolated pegs are stuck");
}


static void test_score_calculation(void)
{
    PBBoard board;

    check(pb_board_decode(&board, B01_RECORD, sizeof(B01_RECORD)) == PB_RESULT_OK,
          "B01 decodes for score test");
    check(pb_calculate_score(&board, 0ul) == 2000ul,
          "zero elapsed time uses one second and clamps to maximum");
    check(pb_calculate_score(&board, 45ul) == 2000ul,
          "half par scores double base");
    check(pb_calculate_score(&board, 90ul) == 1000ul,
          "par scores base points");
    check(pb_calculate_score(&board, 180ul) == 500ul,
          "double par scores half base");
    check(pb_calculate_score(&board, 360ul) == 250ul,
          "four times par scores minimum");
    check(pb_calculate_score(&board, 10000ul) == 250ul,
          "long elapsed time remains clamped to minimum");
    check(pb_calculate_score(NULL, 90ul) == 0ul,
          "null board has no score");
}


int main(void)
{
    test_decode_records();
    test_decode_rejects_malformed_records();
    test_b01_initial_moves_and_application();
    test_solved_and_stuck_states();
    test_score_calculation();

    if (failures != 0) {
        fprintf(stderr, "%d runtime test(s) failed\n", failures);
        return 1;
    }
    printf("Peg Boards runtime tests passed\n");
    return 0;
}
