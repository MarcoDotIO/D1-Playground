/**
 * Particle Life v2 — Optimized with spatial grid hashing
 * O(N*K) instead of O(N²) where K = average neighbors per cell
 */

#include "particle_life.h"
#include <math.h>

static float randf() { return (float)random(10000) / 10000.0f; }
static float randf_range(float lo, float hi) { return lo + randf() * (hi - lo); }

// Fast inverse sqrt (Quake III style, good enough for particle sim)
static float fast_invsqrt(float x) {
    float xhalf = 0.5f * x;
    int i = *(int*)&x;
    i = 0x5f3759df - (i >> 1);
    x = *(float*)&i;
    x = x * (1.5f - xhalf * x * x);
    return x;
}

ParticleLife::ParticleLife()
    : count(0), paused(false), energy(0), tick(0) {}

void ParticleLife::init() {
    randomSeed(esp_random());
    randomize_rules();

    count = MAX_PARTICLES;
    for (int i = 0; i < count; i++) {
        particles[i].x = randf_range(VP_LEFT + 10, VP_RIGHT - 10);
        particles[i].y = randf_range(VP_TOP + 10, VP_BOTTOM - 10);
        particles[i].vx = randf_range(-0.3f, 0.3f);
        particles[i].vy = randf_range(-0.3f, 0.3f);
        particles[i].species = i % NUM_SPECIES;
    }
}

void ParticleLife::randomize_rules() {
    for (int i = 0; i < NUM_SPECIES; i++) {
        for (int j = 0; j < NUM_SPECIES; j++) {
            if (i == j)
                attraction[i][j] = randf_range(-0.1f, 0.6f);
            else
                attraction[i][j] = randf_range(-1.0f, 1.0f);
        }
    }
}

void ParticleLife::rebuild_grid() {
    for (int r = 0; r < GRID_ROWS; r++)
        for (int c = 0; c < GRID_COLS; c++)
            grid[r][c].count = 0;

    for (int i = 0; i < count; i++) {
        int c = (int)((particles[i].x - VP_LEFT) / GRID_CELL_SIZE);
        int r = (int)((particles[i].y - VP_TOP) / GRID_CELL_SIZE);
        c = constrain(c, 0, GRID_COLS - 1);
        r = constrain(r, 0, GRID_ROWS - 1);
        GridCell &cell = grid[r][c];
        if (cell.count < GRID_MAX_PER_CELL)
            cell.indices[cell.count++] = i;
    }
}

void ParticleLife::update() {
    if (paused) return;
    tick++;

    // Rebuild spatial grid
    rebuild_grid();

    const float max_dist2 = MAX_DIST * MAX_DIST;
    const float inv_max_dist = 1.0f / MAX_DIST;
    const float inv_repel = 1.0f / REPEL_DIST;
    const float range = MAX_DIST - REPEL_DIST;
    const float inv_range = 1.0f / range;
    const float friction = 1.0f - FRICTION;

    for (int i = 0; i < count; i++) {
        float px = particles[i].x, py = particles[i].y;
        uint8_t si = particles[i].species;
        float fx = 0, fy = 0;

        int gc = (int)((px - VP_LEFT) / GRID_CELL_SIZE);
        int gr = (int)((py - VP_TOP) / GRID_CELL_SIZE);

        for (int dr = -1; dr <= 1; dr++) {
            int nr = gr + dr;
            float offy = 0;
            if (nr < 0) { nr += GRID_ROWS; offy = -(float)VP_H; }
            else if (nr >= GRID_ROWS) { nr -= GRID_ROWS; offy = (float)VP_H; }

            for (int dc = -1; dc <= 1; dc++) {
                int nc = gc + dc;
                float offx = 0;
                if (nc < 0) { nc += GRID_COLS; offx = -(float)VP_W; }
                else if (nc >= GRID_COLS) { nc -= GRID_COLS; offx = (float)VP_W; }

                GridCell &cell = grid[nr][nc];
                for (int k = 0; k < cell.count; k++) {
                    int j = cell.indices[k];
                    if (i == j) continue;

                    float dx = (particles[j].x + offx) - px;
                    float dy = (particles[j].y + offy) - py;
                    float dist2 = dx * dx + dy * dy;

                    if (dist2 < 1.0f || dist2 > max_dist2) continue;

                    float inv_dist = fast_invsqrt(dist2);
                    float dist = dist2 * inv_dist;  // dist ≈ sqrt(dist2)
                    float ndx = dx * inv_dist;
                    float ndy = dy * inv_dist;

                    float force;
                    if (dist < REPEL_DIST) {
                        force = (dist * inv_repel - 1.0f) * 2.0f;
                    } else {
                        float a = attraction[si][particles[j].species];
                        float t = (dist - REPEL_DIST) * inv_range;
                        // Smooth bell: 4*t*(1-t) peaks at 0.5, cheaper than branch
                        force = a * 4.0f * t * (1.0f - t);
                    }

                    fx += ndx * force;
                    fy += ndy * force;
                }
            }
        }

        particles[i].vx = (particles[i].vx + fx * FORCE_SCALE) * friction;
        particles[i].vy = (particles[i].vy + fy * FORCE_SCALE) * friction;

        // Clamp velocity
        float spd2 = particles[i].vx * particles[i].vx + particles[i].vy * particles[i].vy;
        if (spd2 > 9.0f) {
            float s = 3.0f * fast_invsqrt(spd2);
            particles[i].vx *= s;
            particles[i].vy *= s;
        }

        particles[i].x += particles[i].vx;
        particles[i].y += particles[i].vy;
        wrap_position(particles[i]);
    }

    if (tick % 10 == 0) energy = compute_energy();
}

void ParticleLife::spawn_at(float x, float y, int n, int species) {
    while (n > 0 && count < MAX_PARTICLES) {
        particles[count].x = x + randf_range(-20, 20);
        particles[count].y = y + randf_range(-20, 20);
        particles[count].vx = randf_range(-1.0f, 1.0f);
        particles[count].vy = randf_range(-1.0f, 1.0f);
        particles[count].species = (species >= 0) ? species : random(NUM_SPECIES);
        wrap_position(particles[count]);
        count++;
        n--;
    }
}

void ParticleLife::touch_disturb(float tx, float ty, float radius, float force) {
    float r2 = radius * radius;
    for (int i = 0; i < count; i++) {
        float dx = particles[i].x - tx;
        float dy = particles[i].y - ty;
        if (dx > VP_W / 2) dx -= VP_W;
        if (dx < -VP_W / 2) dx += VP_W;
        if (dy > VP_H / 2) dy -= VP_H;
        if (dy < -VP_H / 2) dy += VP_H;

        float d2 = dx * dx + dy * dy;
        if (d2 < r2 && d2 > 1.0f) {
            float inv_d = fast_invsqrt(d2);
            float dist = d2 * inv_d;
            float str = force * (1.0f - dist / radius);
            particles[i].vx += dx * inv_d * str;
            particles[i].vy += dy * inv_d * str;
        }
    }
}

uint16_t ParticleLife::get_color(int index) {
    return SPECIES_COLORS[particles[index].species % NUM_SPECIES];
}

uint16_t ParticleLife::get_color_dim(int index) {
    return SPECIES_COLORS_DIM[particles[index].species % NUM_SPECIES];
}

float ParticleLife::compute_energy() {
    float e = 0;
    for (int i = 0; i < count; i++)
        e += particles[i].vx * particles[i].vx + particles[i].vy * particles[i].vy;
    return e / count;
}

void ParticleLife::wrap_position(Particle &p) {
    if (p.x < VP_LEFT) p.x += VP_W;
    if (p.x >= VP_RIGHT) p.x -= VP_W;
    if (p.y < VP_TOP) p.y += VP_H;
    if (p.y >= VP_BOTTOM) p.y -= VP_H;
}
