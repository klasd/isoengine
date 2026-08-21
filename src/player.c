#include "player.h"
#include <math.h>

#define PLAYER_SPEED  5.0f   /* tiles per second */
#define SNAP_DIST_SQ  0.0001f

void player_init(Player *p, int tile_x, int tile_y)
{
    p->tile_x = tile_x;
    p->tile_y = tile_y;
    p->x      = (float)tile_x;
    p->y      = (float)tile_y;
}

void player_move_to(Player *p, int tile_x, int tile_y)
{
    p->tile_x = tile_x;
    p->tile_y = tile_y;
    /* visual position (x, y) stays where it was — player_update moves it */
}

void player_update(Player *p, float dt)
{
    float dx = (float)p->tile_x - p->x;
    float dy = (float)p->tile_y - p->y;
    float dist_sq = dx * dx + dy * dy;

    if (dist_sq <= SNAP_DIST_SQ) {
        /* Close enough — snap to avoid floating-point drift */
        p->x = (float)p->tile_x;
        p->y = (float)p->tile_y;
        return;
    }

    float dist = sqrtf(dist_sq);
    float move = PLAYER_SPEED * dt;

    if (move >= dist) {
        p->x = (float)p->tile_x;
        p->y = (float)p->tile_y;
    } else {
        p->x += (dx / dist) * move;
        p->y += (dy / dist) * move;
    }
}
