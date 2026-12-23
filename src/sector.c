// Sector traversal adapted from the supplied Junkrunner64
// src/overworld/overworld_render.c, James Lambert (2026).
// MIT license, see Junkrunner64-LICENSE.md.
#include "overworld.h"
#include <math.h>

// The adventure camera has known forward and lateral axes. Project its
// ground footprint directly, then walk the convex loop by sector rows.
void overworld_start(OverworldStep *s, float x,float z,float sn,float cs,
                     float range,float width) {
    Vec2 corners[4];
    int first=0;
    for (int i=0;i<4;i++) {
        float depth=i<2?range:-3;
        float right=(i==0 || i==3?-1:1)*(i<2?width:5);
        corners[i]=(Vec2){(x-depth*sn+right*cs)/SECTOR,
                          (z-depth*cs-right*sn)/SECTOR};
        if (corners[i].y<corners[first].y) first=i;
    }
    for (int i=0;i<4;i++) s->loop[i]=corners[(first+i)&3];
    s->left=0;
    s->right=0;
    s->current_y=s->loop[0].y;
    s->min_x=s->max_x=s->loop[0].x;
}

#define PREV_INDEX(state, current) (((current)+3)&3)
#define NEXT_INDEX(state, current) (((current)+1)&3)

static float overworld_interpolate_x(Vec2* p0, Vec2* p1, float midy) {
    float t = (midy - p0->y) / (p1->y - p0->y);
    return (p1->x - p0->x) * t + p0->x;
}

OverworldSlice overworld_step(OverworldStep* state) {
    float min_x = state->min_x;
    float max_x = state->max_x;

    float next_y = ceilf(state->current_y);

    if (next_y == state->current_y) {
        next_y += 1.0f;
    }

    bool result = true;

    for (int i = 0; i < 4; i += 1) {
        int prev_index = PREV_INDEX(state, state->left);

        Vec2* current_position = &state->loop[state->left];
        Vec2* prev_pos = &state->loop[prev_index];

        if (prev_pos->y < current_position->y) {
            result = false;
            break;
        }

        if (prev_pos->y < next_y) {
            min_x = fminf(min_x, prev_pos->x);
            state->left = prev_index;
        } else {
            state->min_x = overworld_interpolate_x(current_position, prev_pos, next_y);
            min_x = fminf(min_x, state->min_x);
            break;
        }
    }

    for (int i = 0; i < 4; i += 1) {
        int next_index = NEXT_INDEX(state, state->right);

        Vec2* current_position = &state->loop[state->right];
        Vec2* next_pos = &state->loop[next_index];

        if (next_pos->y < current_position->y) {
            result = false;
            break;
        }

        if (next_pos->y < next_y) {
            max_x = fmaxf(max_x, next_pos->x);
            state->right = next_index;
        } else {
            state->max_x = overworld_interpolate_x(current_position, next_pos, next_y);
            max_x = fmaxf(max_x, state->max_x);
            break;
        }
    }

    int y_int = (int)floorf(state->current_y);
    state->current_y = next_y;

    if (y_int < 0 || y_int >= ROWS) {
        return (OverworldSlice){
            .has_more = result && y_int < ROWS
        };
    }

    int min_int = (int)floorf(min_x);

    if (min_int < 0) {
        min_int = 0;
    }

    int max_int = (int)ceilf(max_x);

    if (max_int > COLS) {
        max_int = COLS;
    }

    if (max_int < 0) max_int=0;
    if (min_int > COLS) min_int=COLS;
    return (OverworldSlice){
        .min_x = min_int,
        .max_x = max_int,
        .y = y_int,
        .has_more = result,
    };
}
