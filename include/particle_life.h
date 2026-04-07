/**
 * Particle Life - Emergent Artificial Life Simulator (v2)
 * Optimized with spatial grid, fast math, and direct framebuffer rendering.
 */

#ifndef PARTICLE_LIFE_H
#define PARTICLE_LIFE_H

#include <Arduino.h>

#ifndef MAX_PARTICLES
#define MAX_PARTICLES 400
#endif

#ifndef NUM_SPECIES
#define NUM_SPECIES 6
#endif

#define SCREEN_W 480
#define SCREEN_H 480

// Viewport (particle play area inside the border frame)
#define VP_LEFT   2
#define VP_TOP    16
#define VP_RIGHT  478
#define VP_BOTTOM 462
#define VP_W      (VP_RIGHT - VP_LEFT)
#define VP_H      (VP_BOTTOM - VP_TOP)

// Physics
#define FRICTION       0.05f
#define FORCE_SCALE    0.008f
#define MAX_DIST       100.0f
#define REPEL_DIST     16.0f
#define DT             1.0f

// Spatial grid (cells = MAX_DIST wide, covers full screen)
#define GRID_CELL_SIZE 100
#define GRID_COLS      ((SCREEN_W + GRID_CELL_SIZE - 1) / GRID_CELL_SIZE)  // 5
#define GRID_ROWS      ((SCREEN_H + GRID_CELL_SIZE - 1) / GRID_CELL_SIZE)  // 5
#define GRID_MAX_PER_CELL 80

// Touch
#define TOUCH_RADIUS   60.0f
#define TOUCH_FORCE    2.5f
#define SPAWN_COUNT    10

// Species colors (RGB565) — vivid neon palette
static const uint16_t SPECIES_COLORS[NUM_SPECIES] = {
    0xF9A0,  // Warm orange
    0x07FF,  // Cyan
    0xA7E0,  // Lime
    0xD01F,  // Purple
    0xFFE0,  // Yellow
    0xF81F,  // Magenta
};

// Dimmer versions for trail glow
static const uint16_t SPECIES_COLORS_DIM[NUM_SPECIES] = {
    0x8100,  // Dim orange
    0x0410,  // Dim cyan
    0x5300,  // Dim lime
    0x6808,  // Dim purple
    0x8400,  // Dim yellow
    0x800F,  // Dim magenta
};

struct Particle {
    float x, y;
    float vx, vy;
    uint8_t species;
};

// Spatial hash grid cell
struct GridCell {
    int16_t indices[GRID_MAX_PER_CELL];
    uint8_t count;
};

class ParticleLife {
public:
    Particle particles[MAX_PARTICLES];
    float attraction[NUM_SPECIES][NUM_SPECIES];
    int count;

    bool paused;
    float energy;
    unsigned long tick;

    // Spatial grid
    GridCell grid[GRID_ROWS][GRID_COLS];

    ParticleLife();
    void init();
    void randomize_rules();
    void update();
    void spawn_at(float x, float y, int n, int species = -1);
    void touch_disturb(float tx, float ty, float radius, float force);
    uint16_t get_color(int index);
    uint16_t get_color_dim(int index);
    float compute_energy();

private:
    void rebuild_grid();
    void wrap_position(Particle &p);
};

#endif
