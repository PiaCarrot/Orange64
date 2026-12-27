// Test-only optical zoom. Keep the image at native resolution and use
// all production poses, shaders, clipping, and scene geometry unmodified.
#include <libdragon.h>
#include <t3d/t3d.h>
float ride_lens=1.f;
#define t3d_viewport_set_projection(cam,fov,z0,z1) \
    t3d_viewport_set_projection((cam),(fov)*ride_lens,(z0),(z1))
#include "../src/scene.c"
