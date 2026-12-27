#include "ball_colors.h"
#include "bag.h"

// The battle animation palette supplies the base colors. Many entries in
// data/battle_anims/ball_colors.asm share a placeholder olive, so the
// individual inks and markings come from gfx/items.asm and the Bag tiles.
// Rocket and GS also use gfx/intro/{rocketball,gsball}.pal.
#define SCALE5(x) (((x)*255u+15u)/31u)
#define RGB5(r,g,b) ((SCALE5(r)<<16)|(SCALE5(g)<<8)|SCALE5(b))
enum {
    STOCK, WHITE, BLACK, STEEL, RED, GOLD, BLUE, PURPLE, MAGENTA, OLIVE,
    LEAF, CYAN, SKY, SEA, LIME, ORANGE, TEAL, ROSE, BLUSH, GREEN, MINT,
    GRAPE, PINK, NAVY, SAND, IRON, SLATE, SILVER, BRASS, CARMINE, INDIGO,
    NEST_GREEN, NEST_YELLOW, REPEAT_YELLOW, LUXURY_GOLD, LUXURY_RED,
    FAST_YELLOW, LEVEL_YELLOW, HEAVY_BLUE, MOON_BLUE, MOON_YELLOW,
    PARK_GREEN, PARK_LIME, DUSK_RED, HEAL_PINK, HEAL_BLUE, QUICK_BLUE,
    QUICK_YELLOW, CHERISH_RED, CHERISH_SHADOW, GS_GOLD, ROCKET_RED
};
static const uint32_t ink[]={
    [STOCK]=0,               [WHITE]=RGB5(31,31,31), [BLACK]=RGB5(3,3,5),
    [STEEL]=RGB5(7,7,8),    [RED]=RGB5(30,10,6),    [GOLD]=RGB5(31,26,7),
    [BLUE]=RGB5(9,13,30),   [PURPLE]=RGB5(12,8,18), [MAGENTA]=RGB5(28,2,16),
    [OLIVE]=RGB5(21,21,9),  [LEAF]=RGB5(6,15,10),   [CYAN]=RGB5(0,22,25),
    [SKY]=RGB5(16,25,30),   [SEA]=RGB5(6,13,22),    [LIME]=RGB5(7,20,0),
    [ORANGE]=RGB5(31,15,0), [TEAL]=RGB5(0,19,21),   [ROSE]=RGB5(31,16,19),
    [BLUSH]=RGB5(31,25,26), [GREEN]=RGB5(0,20,9),   [MINT]=RGB5(14,28,22),
    [GRAPE]=RGB5(16,12,24), [PINK]=RGB5(31,16,23),  [NAVY]=RGB5(4,7,16),
    [SAND]=RGB5(27,20,12),  [IRON]=RGB5(10,10,12),  [SLATE]=RGB5(6,10,12),
    [SILVER]=RGB5(24,24,27),[BRASS]=RGB5(28,19,5),  [CARMINE]=RGB5(23,3,0),
    [INDIGO]=RGB5(8,8,31),
    [NEST_GREEN]=RGB5(0,19,7),  [NEST_YELLOW]=RGB5(30,26,12),
    [REPEAT_YELLOW]=RGB5(31,30,8),
    [LUXURY_GOLD]=RGB5(31,28,3),[LUXURY_RED]=RGB5(31,8,0),
    [FAST_YELLOW]=RGB5(31,25,8),[LEVEL_YELLOW]=RGB5(31,27,4),
    [HEAVY_BLUE]=RGB5(0,15,21), [MOON_BLUE]=RGB5(0,21,23),
    [MOON_YELLOW]=RGB5(30,24,8),[PARK_GREEN]=RGB5(0,10,10),
    [PARK_LIME]=RGB5(14,20,5),  [DUSK_RED]=RGB5(25,0,1),
    [HEAL_PINK]=RGB5(29,10,19), [HEAL_BLUE]=RGB5(10,17,24),
    [QUICK_BLUE]=RGB5(0,16,24), [QUICK_YELLOW]=RGB5(30,29,7),
    [CHERISH_RED]=RGB5(31,6,4), [CHERISH_SHADOW]=RGB5(20,7,5),
    [GS_GOLD]=RGB5(31,22,2),    [ROCKET_RED]=RGB5(31,0,0)
};

// The 31 upper vertices form three ten-point rings plus a pole. Bits 0
// and 9 meet at the back. Bits 4 and 5 straddle the front latch. The
// second mask is for highlights and emblems. Wrapping repeats the pattern
// on the lower half. No extra polygons, material changes or texture loads.
typedef struct {
    uint32_t pattern,detail;
    uint8_t top,mark,trim,bottom,band,button,wrap;
} Finish;

#define BIT(i) (1u<<(i))
#define PAIR(i) (BIT(i)|BIT(9-(i)))
#define RINGS(low,mid,high) ((low)|((mid)<<10)|((high)<<20))
#define POLE BIT(30)
#define ALL 0x3ffu
#define FRONT PAIR(4)
#define WINGS PAIR(3)
#define SIDES PAIR(2)
#define BACK PAIR(0)
#define ARCH (RINGS(WINGS,WINGS|PAIR(1),WINGS|PAIR(1)|SIDES)|POLE)
#define CHEVRON RINGS(FRONT,WINGS,SIDES)
#define NODES RINGS(0,SIDES|WINGS,SIDES)
#define CROSS RINGS(FRONT|BACK,WINGS|PAIR(1),SIDES)
#define STRIPE (RINGS(FRONT,FRONT,FRONT|BACK)|POLE)
#define DISC (RINGS(0,0,ALL)|POLE)

static const Finish finish[]={
    // Ordered by permanent Ball index starting at MASTER_BALL ($0200).
    {NODES, RINGS(0,FRONT,0), PURPLE,MAGENTA,WHITE,STOCK,STOCK,STOCK,0},      // Master
    {ARCH, 0, STEEL,GOLD,STOCK,STOCK,STOCK,STOCK,0},                          // Ultra
    {RINGS(0,WINGS,WINGS|SIDES), 0, BLUE,RED,STOCK,STOCK,STOCK,STOCK,0},      // Great
    {0,0, STOCK,STOCK,STOCK,STOCK,STOCK,STOCK,0},                             // Poké
    {RINGS(0x19a,0x0e3,0x316), 0, LEAF,OLIVE,STOCK,STOCK,STOCK,STOCK,0},    // Safari
    {RINGS(0x155,0x2aa,0x155)|POLE, 0, CYAN,STEEL,STOCK,STOCK,STOCK,STOCK,0},// Net
    {DISC|RINGS(0,SIDES,0), RINGS(BACK|SIDES,0,0), SKY,WHITE,SEA,STOCK,STOCK,STOCK,0}, // Dive
    {RINGS(PAIR(1),FRONT|WINGS,SIDES), 0, NEST_GREEN,NEST_YELLOW,STOCK,STOCK,STOCK,STOCK,0},
    {STRIPE|RINGS(0,WINGS,WINGS), RINGS(0,FRONT,0), RED,REPEAT_YELLOW,BLACK,STOCK,STOCK,STOCK,0},
    {DISC|RINGS(0,BACK|SIDES,0), STRIPE, WHITE,STEEL,RED,STOCK,STOCK,STOCK,0}, // Timer
    {RINGS(0,ALL,0), RINGS(0,0,WINGS|FRONT), BLACK,LUXURY_RED,LUXURY_GOLD,BLACK,LUXURY_GOLD,LUXURY_RED,0},
    {0,0, WHITE,STOCK,STOCK,STOCK,RED,STOCK,0},                                // Premier
    {RINGS(SIDES,WINGS,WINGS|FRONT)|POLE,0, ORANGE,FAST_YELLOW,STOCK,STOCK,STOCK,STOCK,0},
    {DISC|RINGS(0,BACK|SIDES,0),CHEVRON, LEVEL_YELLOW,BLACK,RED,STOCK,STOCK,STOCK,0},
    {STRIPE|RINGS(0,WINGS,0),RINGS(0,FRONT,0), TEAL,RED,WHITE,STOCK,STOCK,STOCK,0}, // Lure
    {RINGS(WINGS,SIDES,0),0, STEEL,HEAVY_BLUE,STOCK,STOCK,STOCK,STOCK,0},
    {RINGS(FRONT,FRONT|WINGS,WINGS),0, ROSE,BLUSH,STOCK,STOCK,STOCK,STOCK,0}, // Love
    {RINGS(SIDES,WINGS,FRONT),RINGS(0,FRONT,0), LIME,RED,GOLD,STOCK,STOCK,STOCK,0}, // Friend
    {RINGS(0x01f,0x01f,0x01f),RINGS(0,BIT(4),FRONT|BIT(6)), BLACK,MOON_BLUE,MOON_YELLOW,STOCK,STOCK,STOCK,0},
    {0,0, PARK_GREEN,STOCK,STOCK,STOCK,PARK_LIME,STOCK,0},
    {RINGS(BIT(5),FRONT,BIT(4)),0, RED,WHITE,STOCK,STOCK,IRON,STOCK,0},        // Sport
    {RINGS(WINGS|PAIR(1),FRONT|BACK,SIDES),0, GREEN,BLACK,STOCK,GREEN,DUSK_RED,STOCK,1},
    {RINGS(SIDES|PAIR(1),WINGS,0),0, HEAL_PINK,WHITE,STOCK,STOCK,HEAL_BLUE,STOCK,0},
    {CROSS,0, QUICK_BLUE,QUICK_YELLOW,STOCK,QUICK_BLUE,STOCK,QUICK_YELLOW,1},
    {RINGS(SIDES,SIDES,0),0, CHERISH_RED,CHERISH_SHADOW,STOCK,CHERISH_RED,BLACK,CHERISH_RED,1},
    {DISC|RINGS(0,FRONT,0),0, PINK,GRAPE,STOCK,GRAPE,STOCK,STOCK,0},          // Dream
    {CROSS, RINGS(SIDES,0,FRONT|BACK), NAVY,CYAN,GOLD,NAVY,STOCK,STOCK,1},    // Beast

    // Strange through Origin alias the same gray Rocket tile in the
    // supplied Bag. Differentiate them with the nearby color families,
    // wooden lower shells and brass catches on the Hisuian variants.
    {0,0, MINT,STOCK,STOCK,MINT,WHITE,STOCK,0},                                // Strange
    {0,0, RED,STOCK,STOCK,SAND,STOCK,BRASS,0},                                 // Hisuian Poké
    {RINGS(0,WINGS,WINGS|SIDES),0, SEA,RED,STOCK,SAND,STOCK,BRASS,0},           // Hisuian Great
    {ARCH,0, BLACK,GOLD,STOCK,SAND,STOCK,BRASS,0},                              // Hisuian Ultra
    {0,0, IRON,STOCK,STOCK,SAND,STOCK,BRASS,0},                                // Hisuian Heavy
    {RINGS(WINGS,WINGS,0),0, SLATE,RED,STOCK,SAND,STOCK,BRASS,0},              // Leaden
    {ARCH,0, SLATE,GOLD,STOCK,SAND,STOCK,BRASS,0},                              // Gigaton
    {RINGS(0,FRONT,WINGS),0, SKY,WHITE,STOCK,SAND,STOCK,BRASS,0},              // Feather
    {RINGS(WINGS,SIDES,0),RINGS(0,FRONT,WINGS), SKY,RED,WHITE,SAND,STOCK,BRASS,0}, // Wing
    {ARCH,RINGS(0,FRONT,0), SEA,GOLD,WHITE,SAND,STOCK,BRASS,0},                 // Jet
    {RINGS(SIDES,WINGS,FRONT),DISC, CARMINE,RED,GOLD,RED,BRASS,GOLD,0},         // Origin
    {RINGS(BIT(4)|BIT(6),BIT(4)|BIT(5),FRONT),RINGS(SIDES,SIDES,0), BLACK,ROCKET_RED,INDIGO,BLACK,SILVER,ROCKET_RED,0},
    {RINGS(0,FRONT,0)|POLE,0, BRASS,GS_GOLD,STOCK,SILVER,STOCK,SILVER,0}
};
_Static_assert(sizeof(finish)/sizeof(finish[0])==40,"IslandWalker Ball pocket");

static uint32_t paint_shade(uint32_t color,unsigned light,unsigned glint) {
    // Mix the colored surface and glint with three integer multiplies.
    unsigned shade=light>glint?light-glint:0;
    uint32_t rb=((color&0xff00ffu)*shade>>8)&0xff00ffu;
    uint32_t g=((color&0x00ff00u)*shade>>8)&0x00ff00u;
    return rb+g+glint*0x010101u;
}

uint32_t pickup_lid(uint16_t item,uint32_t rgb) {
    if (item<BAG_TM_FOCUS_PUNCH || item>=BAG_HM_CUT) return rgb;
    // The red mesh bakes brightness into red and the white glint into green.
    unsigned light=(rgb>>16)&255, green=(rgb>>8)&255;
    return paint_shade(0xffde13,light,green>40?green-40:0);
}

uint32_t ball_color(uint16_t ball_id,int vertex_index,uint32_t rgb) {
    unsigned id=(unsigned)ball_id-0x0200u, i=(unsigned)vertex_index;
    if (id==3 || id>=sizeof(finish)/sizeof(finish[0]) || i>=124) return rgb;
    const Finish *f=&finish[id];
    unsigned paint,light,glint=0;
    if (i<62) {
        uint32_t spot=BIT(i<31?i:i-31);
        paint=i<31?f->top:f->bottom;
        if (i<31 || f->wrap) {
            if (f->detail&spot) paint=f->trim;
            else if (f->pattern&spot) paint=f->mark;
        }
        // pickup.py bakes directional light into red on both shells and
        // stores the upper shell's specular spot in green above level 40.
        light=(rgb>>16)&255;
        unsigned g=(rgb>>8)&255;
        if (i<31 && g>40) glint=g-40;
    } else {
        paint=i<110?f->band:f->button;
        light=i<72?256:i<82?210:i<96?172:i<110?227:256;
    }
    if (!paint) return rgb;
    return paint_shade(ink[paint],light,glint);
}
