#ifndef PEGBOARDS_RUNTIME_PEGBOARDS_RUNTIME_H
#define PEGBOARDS_RUNTIME_PEGBOARDS_RUNTIME_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PB_BOARD_HEADER_BYTES 12u
#define PB_MAX_WIDTH 32u
#define PB_MAX_HEIGHT 18u
#define PB_MAX_CELLS 576u
#define PB_MAX_PLANE_BYTES 72u

#define PB_AXIS_HORIZONTAL 0x01u
#define PB_AXIS_VERTICAL 0x02u
#define PB_AXIS_DIAGONAL_DOWN 0x04u
#define PB_AXIS_DIAGONAL_UP 0x08u
#define PB_AXIS_ALL 0x0Fu

#define PB_FLAG_TWO_PLAYER 0x01u

typedef enum PBResult {
    PB_RESULT_OK = 0,
    PB_RESULT_NULL_ARGUMENT = 1,
    PB_RESULT_RECORD_SIZE = 2,
    PB_RESULT_RECORD_VALUE = 3,
    PB_RESULT_INVALID_MOVE = 4
} PBResult;

typedef struct PBBoard {
    unsigned char number;
    unsigned char difficulty;
    unsigned char width;
    unsigned char height;
    unsigned char direction_mask;
    unsigned char flags;
    unsigned char hole_count;
    unsigned char initial_peg_count;
    unsigned short par_seconds;
    unsigned short base_points;
    unsigned short cell_count;
    unsigned char plane_bytes;
    const unsigned char *hole_plane;
    const unsigned char *initial_peg_plane;
} PBBoard;

typedef struct PBState {
    unsigned char pegs[PB_MAX_PLANE_BYTES];
    unsigned char peg_count;
} PBState;

PBResult pb_board_decode(
    PBBoard *board,
    const unsigned char *record,
    size_t record_size
);

void pb_state_init(PBState *state, const PBBoard *board);

int pb_board_has_hole(const PBBoard *board, int x, int y);
int pb_state_has_peg(const PBBoard *board, const PBState *state, int x, int y);

int pb_move_is_legal(
    const PBBoard *board,
    const PBState *state,
    int source_x,
    int source_y,
    int dx,
    int dy
);

PBResult pb_apply_move(
    const PBBoard *board,
    PBState *state,
    int source_x,
    int source_y,
    int dx,
    int dy
);

unsigned int pb_count_legal_moves(const PBBoard *board, const PBState *state);
int pb_state_is_solved(const PBState *state);
int pb_state_is_stuck(const PBBoard *board, const PBState *state);
unsigned long pb_calculate_score(
    const PBBoard *board,
    unsigned long elapsed_seconds
);

#ifdef __cplusplus
}
#endif

#endif
