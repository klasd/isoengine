#pragma once
/*
 * player.h — player entity
 *
 * The player has a tile-grid destination (tile_x, tile_y) and a fractional
 * visual position (x, y) that smoothly interpolates towards it each frame.
 * Clicking a non-solid, in-bounds tile sets a new destination.
 */

typedef struct {
    int   tile_x;   /* destination tile (integer grid) */
    int   tile_y;
    float x;        /* current visual position (fractional tile coords) */
    float y;
} Player;

/* Place the player at the given tile coordinate (visual position snaps immediately). */
void player_init(Player *p, int tile_x, int tile_y);

/* Set a new destination tile; the visual position catches up via player_update. */
void player_move_to(Player *p, int tile_x, int tile_y);

/* Advance the visual position toward the destination.  Call once per frame. */
void player_update(Player *p, float dt);
