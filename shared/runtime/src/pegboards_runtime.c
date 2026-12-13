#include "pegboards/runtime/pegboards_runtime.h"

#include <string.h>


static int pb_bit_get(const unsigned char *plane, unsigned int index)
{
    unsigned char mask;
    mask = (unsigned char)(0x80u >> (index & 7u));
    return (plane[index >> 3u] & mask) != 0u;
}


static void pb_bit_set(unsigned char *plane, unsigned int index, int enabled)
{
    unsigned char mask;
    mask = (unsigned char)(0x80u >> (index & 7u));
    if (enabled) {
        plane[index >> 3u] = (unsigned char)(plane[index >> 3u] | mask);
    } else {
        plane[index >> 3u] = (unsigned char)(plane[index >> 3u] & (unsigned char)~mask);
    }
}


static unsigned int pb_count_bits(const unsigned char *plane, unsigned int cells)
{
    unsigned int index;
    unsigned int count;
    count = 0u;
    for (index = 0u; index < cells; ++index) {
        if (pb_bit_get(plane, index)) {
            ++count;
        }
    }
    return count;
}


static int pb_coordinate_index(const PBBoard *board, int x, int y, unsigned int *index)
{
    if (board == NULL || index == NULL || x < 0 || y < 0) {
        return 0;
    }
    if (x >= (int)board->width || y >= (int)board->height) {
        return 0;
    }
    *index = (unsigned int)y * (unsigned int)board->width + (unsigned int)x;
    return 1;
}


static unsigned char pb_axis_for_direction(int dx, int dy)
{
    if ((dx == 1 || dx == -1) && dy == 0) {
        return PB_AXIS_HORIZONTAL;
    }
    if (dx == 0 && (dy == 1 || dy == -1)) {
        return PB_AXIS_VERTICAL;
    }
    if ((dx == 1 && dy == 1) || (dx == -1 && dy == -1)) {
        return PB_AXIS_DIAGONAL_DOWN;
    }
    if ((dx == 1 && dy == -1) || (dx == -1 && dy == 1)) {
        return PB_AXIS_DIAGONAL_UP;
    }
    return 0u;
}


PBResult pb_board_decode(
    PBBoard *board,
    const unsigned char *record,
    size_t record_size
)
{
    unsigned int cells;
    unsigned int plane_bytes;
    unsigned int required_size;
    unsigned int index;
    const unsigned char *holes;
    const unsigned char *pegs;

    if (board == NULL || record == NULL) {
        return PB_RESULT_NULL_ARGUMENT;
    }
    if (record_size < PB_BOARD_HEADER_BYTES) {
        return PB_RESULT_RECORD_SIZE;
    }
    if (record[0] == 0u || record[1] > 2u) {
        return PB_RESULT_RECORD_VALUE;
    }
    if (record[2] == 0u || record[2] > PB_MAX_WIDTH
        || record[3] == 0u || record[3] > PB_MAX_HEIGHT) {
        return PB_RESULT_RECORD_VALUE;
    }
    if (record[4] == 0u || (record[4] & (unsigned char)~PB_AXIS_ALL) != 0u) {
        return PB_RESULT_RECORD_VALUE;
    }
    if ((record[5] & (unsigned char)~PB_FLAG_TWO_PLAYER) != 0u) {
        return PB_RESULT_RECORD_VALUE;
    }

    cells = (unsigned int)record[2] * (unsigned int)record[3];
    plane_bytes = (cells + 7u) / 8u;
    required_size = PB_BOARD_HEADER_BYTES + 2u * plane_bytes;
    if (record_size != (size_t)required_size) {
        return PB_RESULT_RECORD_SIZE;
    }

    holes = record + PB_BOARD_HEADER_BYTES;
    pegs = holes + plane_bytes;
    if (record[6] == 0u || record[7] < 2u || record[7] > record[6]) {
        return PB_RESULT_RECORD_VALUE;
    }
    if (pb_count_bits(holes, cells) != (unsigned int)record[6]
        || pb_count_bits(pegs, cells) != (unsigned int)record[7]) {
        return PB_RESULT_RECORD_VALUE;
    }
    for (index = 0u; index < cells; ++index) {
        if (pb_bit_get(pegs, index) && !pb_bit_get(holes, index)) {
            return PB_RESULT_RECORD_VALUE;
        }
    }
    for (index = cells; index < plane_bytes * 8u; ++index) {
        if (pb_bit_get(holes, index) || pb_bit_get(pegs, index)) {
            return PB_RESULT_RECORD_VALUE;
        }
    }

    board->number = record[0];
    board->difficulty = record[1];
    board->width = record[2];
    board->height = record[3];
    board->direction_mask = record[4];
    board->flags = record[5];
    board->hole_count = record[6];
    board->initial_peg_count = record[7];
    board->par_seconds = (unsigned short)(((unsigned short)record[8] << 8u) | record[9]);
    board->base_points = (unsigned short)(((unsigned short)record[10] << 8u) | record[11]);
    board->cell_count = (unsigned short)cells;
    board->plane_bytes = (unsigned char)plane_bytes;
    board->hole_plane = holes;
    board->initial_peg_plane = pegs;
    return PB_RESULT_OK;
}


void pb_state_init(PBState *state, const PBBoard *board)
{
    if (state == NULL) {
        return;
    }
    memset(state->pegs, 0, sizeof(state->pegs));
    state->peg_count = 0u;
    if (board == NULL || board->initial_peg_plane == NULL
        || board->plane_bytes > PB_MAX_PLANE_BYTES) {
        return;
    }
    memcpy(state->pegs, board->initial_peg_plane, board->plane_bytes);
    state->peg_count = board->initial_peg_count;
}


int pb_board_has_hole(const PBBoard *board, int x, int y)
{
    unsigned int index;
    if (!pb_coordinate_index(board, x, y, &index) || board->hole_plane == NULL) {
        return 0;
    }
    return pb_bit_get(board->hole_plane, index);
}


int pb_state_has_peg(const PBBoard *board, const PBState *state, int x, int y)
{
    unsigned int index;
    if (state == NULL || !pb_coordinate_index(board, x, y, &index)) {
        return 0;
    }
    return pb_bit_get(state->pegs, index);
}


int pb_move_is_legal(
    const PBBoard *board,
    const PBState *state,
    int source_x,
    int source_y,
    int dx,
    int dy
)
{
    unsigned char axis;
    int over_x;
    int over_y;
    int destination_x;
    int destination_y;

    if (board == NULL || state == NULL) {
        return 0;
    }
    axis = pb_axis_for_direction(dx, dy);
    if (axis == 0u || (board->direction_mask & axis) == 0u) {
        return 0;
    }
    over_x = source_x + dx;
    over_y = source_y + dy;
    destination_x = source_x + 2 * dx;
    destination_y = source_y + 2 * dy;
    if (!pb_board_has_hole(board, source_x, source_y)
        || !pb_board_has_hole(board, over_x, over_y)
        || !pb_board_has_hole(board, destination_x, destination_y)) {
        return 0;
    }
    return pb_state_has_peg(board, state, source_x, source_y)
        && pb_state_has_peg(board, state, over_x, over_y)
        && !pb_state_has_peg(board, state, destination_x, destination_y);
}


PBResult pb_apply_move(
    const PBBoard *board,
    PBState *state,
    int source_x,
    int source_y,
    int dx,
    int dy
)
{
    unsigned int source;
    unsigned int over;
    unsigned int destination;

    if (board == NULL || state == NULL) {
        return PB_RESULT_NULL_ARGUMENT;
    }
    if (!pb_move_is_legal(board, state, source_x, source_y, dx, dy)) {
        return PB_RESULT_INVALID_MOVE;
    }
    pb_coordinate_index(board, source_x, source_y, &source);
    pb_coordinate_index(board, source_x + dx, source_y + dy, &over);
    pb_coordinate_index(board, source_x + 2 * dx, source_y + 2 * dy, &destination);
    pb_bit_set(state->pegs, source, 0);
    pb_bit_set(state->pegs, over, 0);
    pb_bit_set(state->pegs, destination, 1);
    --state->peg_count;
    return PB_RESULT_OK;
}


unsigned int pb_count_legal_moves(const PBBoard *board, const PBState *state)
{
    static const int directions[8][2] = {
        {-1, -1}, {0, -1}, {1, -1},
        {-1, 0},            {1, 0},
        {-1, 1},  {0, 1},  {1, 1}
    };
    unsigned int count;
    unsigned int direction;
    int x;
    int y;

    if (board == NULL || state == NULL) {
        return 0u;
    }
    count = 0u;
    for (y = 0; y < (int)board->height; ++y) {
        for (x = 0; x < (int)board->width; ++x) {
            for (direction = 0u; direction < 8u; ++direction) {
                if (pb_move_is_legal(
                        board,
                        state,
                        x,
                        y,
                        directions[direction][0],
                        directions[direction][1])) {
                    ++count;
                }
            }
        }
    }
    return count;
}


int pb_state_is_solved(const PBState *state)
{
    return state != NULL && state->peg_count == 1u;
}


int pb_state_is_stuck(const PBBoard *board, const PBState *state)
{
    return state != NULL
        && state->peg_count > 1u
        && pb_count_legal_moves(board, state) == 0u;
}


unsigned long pb_calculate_score(
    const PBBoard *board,
    unsigned long elapsed_seconds
)
{
    unsigned long product;
    unsigned long raw_score;
    unsigned long remainder;
    unsigned long minimum_score;
    unsigned long maximum_score;

    if (board == NULL) {
        return 0ul;
    }
    if (elapsed_seconds == 0ul) {
        elapsed_seconds = 1ul;
    }

    product = (unsigned long)board->base_points
        * (unsigned long)board->par_seconds;
    raw_score = product / elapsed_seconds;
    remainder = product % elapsed_seconds;
    if (remainder >= elapsed_seconds / 2ul + elapsed_seconds % 2ul) {
        ++raw_score;
    }

    minimum_score = (unsigned long)board->base_points / 4ul;
    maximum_score = (unsigned long)board->base_points * 2ul;
    if (raw_score < minimum_score) {
        return minimum_score;
    }
    if (raw_score > maximum_score) {
        return maximum_score;
    }
    return raw_score;
}
