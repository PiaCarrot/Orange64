#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum IndoorRoom {
    ROOM_OUTSIDE = -1,
    ROOM_HOME_1F, ROOM_HOME_2F, ROOM_LAB, ROOM_LAB_B1, ROOM_NEIGHBOR, ROOM_IVY_HOUSE,
    ROOM_POKECENTER_2F, ROOM_TRADE_CENTER, ROOM_COLOSSEUM,
    ROOM_TIME_CAPSULE, ROOM_TANGELO_NORTH_HOUSE, ROOM_TANGELO_EAST_HOUSE,
    ROOM_TANGELO_WEST_HOUSE, ROOM_TANGELO_SOUTH_HOUSE, ROOM_TANGELO_CENTER,
    ROOM_TANGELO_MART, ROOM_ROUTE_51_GATE, ROOM_ROUTE_51_GATE_2F,
    ROOM_ROUTE_52_GATE, ROOM_ROUTE_52_GATE_2F, ROOM_JUNGLE_HOUSE,
    ROOM_ROUTE_52_CENTER, ROOM_MIKAN_CENTER, ROOM_MIKAN_MART,
    ROOM_MIKAN_HOUSE, ROOM_BERRY_MASTER_HOUSE, ROOM_MIKAN_GYM,
    ROOM_RANCH_BARN, ROOM_RANCH_HOUSE, ROOM_ARIAS_HOUSE,
    ROOM_THICKET_HOUSE, ROOM_CISSYS_HOUSE, ROOM_ROUTE_53_GATE,
    ROOM_ROUTE_53_GATE_2F,
    ROOM_HANGAR,  // Original N64 room. Append to preserve all source room IDs.
    ROOM_COUNT
} IndoorRoom;

// Tile at the west end of each pair of dining chairs. The other pair
// is three tiles to the east, facing back across the same tabletop.
static inline int dining_left(int room) {
    switch(room) {
        case ROOM_HOME_1F:return 4;
        case ROOM_IVY_HOUSE:case ROOM_RANCH_HOUSE:return 6;
        case ROOM_NEIGHBOR:case ROOM_CISSYS_HOUSE:case ROOM_TANGELO_NORTH_HOUSE:
        case ROOM_TANGELO_EAST_HOUSE:case ROOM_TANGELO_WEST_HOUSE:
        case ROOM_JUNGLE_HOUSE:case ROOM_MIKAN_HOUSE:case ROOM_BERRY_MASTER_HOUSE:
        case ROOM_ARIAS_HOUSE:case ROOM_THICKET_HOUSE:return 2;
        default:return -1;
    }
}

// Facing for a seated resident. +1 east, -1 west, +2 south, 0 no seat.
// Only the two-sided dining tables above use the player's sit interaction.
int indoor_chair(int room,int x,int z);

// Original constants/collision_constants.asm values. One movement tile is
// 16x16 source pixels, half a metatile in each direction. North is -z.
enum IndoorCollision {
    IN_FLOOR = 0x00, IN_WALL = 0x07, IN_WARP_CARPET_DOWN = 0x70,
    IN_DOOR = 0x71, IN_LADDER = 0x72, IN_WARP_CARPET_LEFT = 0x76,
    IN_STAIRCASE = 0x7a, IN_WARP_PANEL = 0x7c, IN_WARP_CARPET_RIGHT = 0x7e,
    IN_COUNTER = 0x90, IN_BOOKSHELF = 0x91, IN_PC = 0x93,
    IN_TOWN_MAP = 0x95, IN_MART_SHELF = 0x96, IN_TV = 0x97,
    IN_PC_2F_SIGN = 0x98, IN_HOP_RIGHT = 0xa0, IN_HOP_LEFT = 0xa1,
    IN_HOP_UP = 0xa2, IN_HOP_DOWN = 0xa3, IN_UP_WALL = 0xb2,
};

int indoor_width(int room);
int indoor_height(int room);
// The map before scripted changes, including the initial bed and poster.
// Invalid coordinates are solid. Check moving people and items separately.
int indoor_collision(int room, int x, int z);
bool indoor_walkable(int room, int x, int z);

typedef struct {
    uint8_t x, z;
    int8_t target;  // IndoorRoom or ROOM_OUTSIDE for outdoor/dynamic exits
    uint8_t index;  // One-based warp number on target map, 255 for last Center
    uint16_t map;   // Destination group << 8 | number, 0 for dynamic
} IndoorWarp;
uint16_t indoor_map(int room);
int indoor_by_map(uint16_t map);
const IndoorWarp *indoor_at(int room, int index);  // One-based

// Returns NULL if no warp exists. The lab warp at (0,5) is a walkable
// floor cover until Ivy opens it. Only then should it behave as IN_LADDER.
// Front-door carpets fire on leaving south. Stairs/ladders fire on entry.
const IndoorWarp *indoor_warp(int room, int x, int z);

// Each bank starts with its RGBA5551 palettes, then 1 KiB per page.
enum { INDOOR_BANKS = 2, INDOOR_PAGES = 13, INDOOR_PAGE_WIDTH = 64, INDOOR_PAGE_HEIGHT = 32,
       INDOOR_PALETTES = INDOOR_PAGES * 16,
       INDOOR_PAGE_BYTES = INDOOR_PAGE_WIDTH * INDOOR_PAGE_HEIGHT / 2,
       INDOOR_BYTES = INDOOR_PALETTES * 2 + INDOOR_PAGES * INDOOR_PAGE_BYTES };
typedef struct {
    uint8_t page, u, v, w, h;
} IndoorTexture;
typedef enum IndoorMaterial {
    IT_WOOD_FLOOR, IT_TILE_FLOOR, IT_BLUE_CARPET, IT_LAB_FLOOR,
    IT_WOOD_WALL, IT_LAB_WALL, IT_POOL_FLOOR, IT_LAB_DARK,
    IT_HOME_RUG, IT_LAB_RUG, IT_STAIRS_UP, IT_STAIRS_DOWN, IT_HATCH,
    IT_LADDER_DOWN, IT_LADDER_UP,
    IT_PALM, IT_BED, IT_BOOKCASE, IT_GREY_SHELF,
    IT_TABLE_TOP, IT_CHAIR_SEAT, IT_KOA, IT_DRAWERS, IT_TOWN_MAP,
    IT_STOVE, IT_HOB, IT_SINK, IT_BASIN, IT_FRIDGE,
    IT_HEALER, IT_LAB_PC, IT_BASEMENT_PC, IT_BIN,
    IT_RADAR, IT_SERVER, IT_SERVER_ALT,
    IT_LAB_BOOKCASE, IT_PLANTER, IT_LAB_WINDOW, IT_NOTES, IT_POOL_STAIRS,
    IT_STARTER_COUNTER, IT_GS_COUNTER, IT_COUNTER_EDGE, IT_POOL_EDGE,
    IT_POOL_WATER, IT_PAPERS,
    IT_BALL, IT_GS_BALL, IT_SEA_MAP, IT_PIKACHU_DOLL, IT_EEVEE_DOLL,
    IT_GYARADOS_A, IT_GYARADOS_B,
    IT_WATER_A, IT_WATER_B, IT_WATER_C, IT_WATER_D,
    IT_WATERLINE_A, IT_WATERLINE_B, IT_WATERLINE_C, IT_WATERLINE_D,
    IT_LOFT_BOOKCASE, IT_BINDINGS, IT_JOURNAL,
    IT_COTTAGE_WALL, IT_RESEARCH_WALL, IT_WOVEN_RUG,
    IT_CARPET_TREAD, IT_CARPET_RISER,
    // Pages of the second bank, selected for island interiors.
    IT_IS_CLINIC_TILE, IT_IS_CLINIC_WALL, IT_IS_RESTORE,
    IT_IS_RED_COUNTER, IT_IS_CENTER_SEAL, IT_IS_PULSE,
    IT_IS_LINK_DOOR, IT_IS_TERMINAL, IT_IS_ARROW,
    IT_IS_STAIRS, IT_IS_MARKET_TILE, IT_IS_MARKET_STOCK,
    IT_IS_STEEL, IT_IS_MARKET_GLASS, IT_IS_BASKET,
    IT_IS_TILL, IT_IS_PARQUET, IT_IS_CABIN,
    IT_IS_LINK_TILE, IT_IS_NAV_CHART, IT_IS_CLOCK, IT_IS_LINK_MACHINE, IT_IS_LINK_TRADE_CENTER,
    IT_IS_LINK_COLOSSEUM, IT_IS_PINK_WEAVE, IT_IS_TATAMI,
    IT_IS_TATAMI_SMALL, IT_IS_BOOKS, IT_IS_DRESSER,
    IT_IS_KOA, IT_IS_BARN_TILE, IT_IS_HAY,
    IT_IS_DECK, IT_IS_POOL, IT_IS_CLIFF,
    IT_IS_STONE, IT_IS_RODS, IT_IS_STARS,
    IT_IS_TV, IT_IS_GATEWAY, IT_IS_WATER_SEAL,
    IT_IS_TIMBER, IT_IS_ROSE_RUG, IT_IS_SKY_RUG,
    IT_COUNT
} IndoorMaterial;
extern const IndoorTexture indoor_tex[IT_COUNT];
