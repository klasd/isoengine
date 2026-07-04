#include "tile_map.h"
#include <stdlib.h>
#include <string.h>

TileMap *tile_map_create(int width, int height)
{
    TileMap *map = (TileMap *)malloc(sizeof(TileMap));
    int count = width * height;

    map->width   = width;
    map->height  = height;
    map->tile_id = (uint16_t *)calloc((size_t)count, sizeof(uint16_t));
    map->flags   = (uint8_t  *)calloc((size_t)count, sizeof(uint8_t));

    return map;
}

void tile_map_destroy(TileMap *map)
{
    if (!map) return;
    free(map->tile_id);
    free(map->flags);
    free(map);
}
