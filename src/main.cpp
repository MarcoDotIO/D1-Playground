/**
 * PARTICLE LIFE v3 — Stable Performance Edition
 * Separate canvas + GFX blit (stable) | Spatial grid physics | Auto-cycle
 */

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Arduino_GFX_Library.h>

#include "indicator_display.h"
#include "particle_life.h"

// ─── Display ───
Arduino_ESP32RGBPanel *rgbpanel = nullptr;
Arduino_RGB_Display *gfx = nullptr;
static uint16_t *canvas = nullptr;  // Separate canvas in PSRAM (safe from DMA races)

// ─── Simulation ───
ParticleLife sim;

// ─── Touch ───
static bool touch_active = false;
static int touch_x = 0, touch_y = 0;
static unsigned long last_tap_time = 0, touch_start_time = 0;
static bool touch_was_drag = false;

// ─── Timing ───
static unsigned long last_frame = 0, frame_count = 0;
static float fps = 0;

// ─── UI ───
static char status_text[64] = "";
static unsigned long status_expire = 0, last_universe_change = 0;
#define AUTO_CYCLE_MS 45000

static const char *UNIVERSE_NAMES[] = {
    "Primordial Soup", "Crystal Garden", "Neural Web",
    "Coral Reef", "Stellar Nursery", "Quantum Foam",
    "Mycelium Network", "Tidal Pool", "Electric Dreams",
    "Bioluminescence", "Symbiosis", "Aurora",
};
#define NUM_NAMES (sizeof(UNIVERSE_NAMES) / sizeof(UNIVERSE_NAMES[0]))
static int uni_idx = 0, uni_gen = 1;

// ═══════════════════════════════════════════════
//   IO Expander + ST7701S (compacted)
// ═══════════════════════════════════════════════

void pca_w(uint8_t r,uint8_t v){Wire.beginTransmission(PCA9535_ADDR);Wire.write(r);Wire.write(v);Wire.endTransmission();}
uint8_t pca_r(uint8_t r){Wire.beginTransmission(PCA9535_ADDR);Wire.write(r);Wire.endTransmission(false);Wire.requestFrom((uint8_t)PCA9535_ADDR,(uint8_t)1);return Wire.read();}
void pca_bit(uint8_t b,bool v){uint8_t c=pca_r(0x02);if(v)c|=(1<<b);else c&=~(1<<b);pca_w(0x02,c);}
void pca_out(uint8_t b){uint8_t c=pca_r(0x06);c&=~(1<<b);pca_w(0x06,c);}

#define SCLK 41
#define MOSI_PIN 48
static void spi9(uint16_t d){for(int n=0;n<9;n++){digitalWrite(MOSI_PIN,(d&0x0100)?1:0);d<<=1;digitalWrite(SCLK,1);delayMicroseconds(10);digitalWrite(SCLK,0);delayMicroseconds(10);}}
static void lcmd(uint8_t c){pca_bit(PCA_LCD_CS,0);delayMicroseconds(10);digitalWrite(SCLK,0);delayMicroseconds(10);spi9(0x2000);digitalWrite(SCLK,1);delayMicroseconds(10);digitalWrite(SCLK,0);pca_bit(PCA_LCD_CS,1);delayMicroseconds(10);pca_bit(PCA_LCD_CS,0);delayMicroseconds(10);spi9((uint16_t)c);pca_bit(PCA_LCD_CS,1);delayMicroseconds(10);}
static void ldat(uint8_t d){pca_bit(PCA_LCD_CS,0);delayMicroseconds(10);digitalWrite(SCLK,0);delayMicroseconds(10);spi9(0x0100|d);digitalWrite(SCLK,1);delayMicroseconds(10);digitalWrite(SCLK,0);delayMicroseconds(10);pca_bit(PCA_LCD_CS,1);delayMicroseconds(10);}
static void st7701s_init(){
    pinMode(SCLK,OUTPUT);pinMode(MOSI_PIN,OUTPUT);digitalWrite(SCLK,1);digitalWrite(MOSI_PIN,1);
    pca_out(PCA_LCD_CS);pca_out(PCA_LCD_RST);pca_bit(PCA_LCD_CS,1);pca_bit(PCA_LCD_RST,1);delay(10);
    pca_bit(PCA_LCD_RST,0);delay(10);pca_bit(PCA_LCD_RST,1);delay(120);
    lcmd(0xFF);ldat(0x77);ldat(0x01);ldat(0x00);ldat(0x00);ldat(0x10);
    lcmd(0xC0);ldat(0x3B);ldat(0x00);lcmd(0xC1);ldat(0x0D);ldat(0x02);lcmd(0xC2);ldat(0x31);ldat(0x05);lcmd(0xC7);ldat(0x04);lcmd(0xCD);ldat(0x08);
    lcmd(0xB0);for(uint8_t d:{0x00,0x11,0x18,0x0E,0x11,0x06,0x07,0x08,0x07,0x22,0x04,0x12,0x0F,0xAA,0x31,0x18})ldat(d);
    lcmd(0xB1);for(uint8_t d:{0x00,0x11,0x19,0x0E,0x12,0x07,0x08,0x08,0x08,0x22,0x04,0x11,0x11,0xA9,0x32,0x18})ldat(d);
    lcmd(0xFF);ldat(0x77);ldat(0x01);ldat(0x00);ldat(0x00);ldat(0x11);
    lcmd(0xB0);ldat(0x60);lcmd(0xB1);ldat(0x32);lcmd(0xB2);ldat(0x07);lcmd(0xB3);ldat(0x80);lcmd(0xB5);ldat(0x49);lcmd(0xB7);ldat(0x85);lcmd(0xB8);ldat(0x21);lcmd(0xC1);ldat(0x78);lcmd(0xC2);ldat(0x78);delay(20);
    lcmd(0xE0);ldat(0x00);ldat(0x1B);ldat(0x02);
    lcmd(0xE1);for(uint8_t d:{0x08,0xA0,0x00,0x00,0x07,0xA0,0x00,0x00,0x00,0x44,0x44})ldat(d);
    lcmd(0xE2);for(uint8_t d:{0x11,0x11,0x44,0x44,0xED,0xA0,0x00,0x00,0xEC,0xA0,0x00,0x00})ldat(d);
    lcmd(0xE3);ldat(0x00);ldat(0x00);ldat(0x11);ldat(0x11);lcmd(0xE4);ldat(0x44);ldat(0x44);
    lcmd(0xE5);for(uint8_t d:{0x0A,0xE9,0xD8,0xA0,0x0C,0xEB,0xD8,0xA0,0x0E,0xED,0xD8,0xA0,0x10,0xEF,0xD8,0xA0})ldat(d);
    lcmd(0xE6);ldat(0x00);ldat(0x00);ldat(0x11);ldat(0x11);lcmd(0xE7);ldat(0x44);ldat(0x44);
    lcmd(0xE8);for(uint8_t d:{0x09,0xE8,0xD8,0xA0,0x0B,0xEA,0xD8,0xA0,0x0D,0xEC,0xD8,0xA0,0x0F,0xEE,0xD8,0xA0})ldat(d);
    lcmd(0xEB);for(uint8_t d:{0x02,0x00,0xE4,0xE4,0x88,0x00,0x40})ldat(d);
    lcmd(0xEC);ldat(0x3C);ldat(0x00);
    lcmd(0xED);for(uint8_t d:{0xAB,0x89,0x76,0x54,0x02,0xFF,0xFF,0xFF,0xFF,0xFF,0xFF,0x20,0x45,0x67,0x98,0xBA})ldat(d);
    lcmd(0x36);ldat(0x10);
    lcmd(0xFF);ldat(0x77);ldat(0x01);ldat(0x00);ldat(0x00);ldat(0x13);lcmd(0xE5);ldat(0xE4);
    lcmd(0xFF);ldat(0x77);ldat(0x01);ldat(0x00);ldat(0x00);ldat(0x00);
    lcmd(0x3A);ldat(0x60);lcmd(0x21);lcmd(0x11);delay(120);lcmd(0x29);delay(120);
    pca_bit(PCA_LCD_CS,1);digitalWrite(SCLK,1);digitalWrite(MOSI_PIN,1);
}

// ═══════════════════════════════════════════════
//   Touch
// ═══════════════════════════════════════════════

bool read_touch(int *x, int *y) {
    Wire.beginTransmission(FT5X06_ADDR);Wire.write(0x02);
    if(Wire.endTransmission(true)!=0)return false;
    Wire.requestFrom((uint8_t)FT5X06_ADDR,(uint8_t)5);
    if(Wire.available()<5)return false;
    uint8_t n=Wire.read()&0x0F;if(n==0)return false;
    uint8_t xh=Wire.read(),xl=Wire.read(),yh=Wire.read(),yl=Wire.read();
    *x=constrain(((xh&0x0F)<<8)|xl,0,479);
    *y=constrain(((yh&0x0F)<<8)|yl,0,479);
    return true;
}

// ═══════════════════════════════════════════════
//   Rendering to separate canvas (DMA-safe)
// ═══════════════════════════════════════════════

// Fade only the viewport area (not the border)
static void IRAM_ATTR fade_viewport() {
    static int fc = 0;
    fc++;
    if (fc % 3 != 0) return;

    for (int y = VP_TOP; y < VP_BOTTOM; y++) {
        uint32_t *row = (uint32_t *)&canvas[y * 480 + VP_LEFT];
        int len = VP_W / 2;
        for (int i = 0; i < len; i++)
            row[i] = (row[i] >> 1) & 0x7BEF7BEF;
    }
}

void render_particles() {
    fade_viewport();

    for (int i = 0; i < sim.count; i++) {
        int px = (int)sim.particles[i].x;
        int py = (int)sim.particles[i].y;
        // Clip to viewport with 2px margin for the dot radius
        if (px < VP_LEFT + 2 || px >= VP_RIGHT - 2 ||
            py < VP_TOP + 2 || py >= VP_BOTTOM - 2) continue;

        uint16_t col = sim.get_color(i);
        int row = py * 480;

        canvas[row + px] = 0xFFFF;
        canvas[row + px - 1] = col; canvas[row + px + 1] = col;
        canvas[row - 480 + px] = col; canvas[row + 480 + px] = col;
        canvas[row - 480 + px - 1] = col; canvas[row - 480 + px + 1] = col;
        canvas[row + 480 + px - 1] = col; canvas[row + 480 + px + 1] = col;
        canvas[row - 960 + px] = col; canvas[row + 960 + px] = col;
        canvas[row + px - 2] = col; canvas[row + px + 2] = col;
    }

    if (touch_active) {
        for (int a = 0; a < 360; a += 5) {
            float rad = a * 0.01745329f;
            int rx = touch_x + (int)(TOUCH_RADIUS * cosf(rad));
            int ry = touch_y + (int)(TOUCH_RADIUS * sinf(rad));
            if (rx >= VP_LEFT && rx < VP_RIGHT && ry >= VP_TOP && ry < VP_BOTTOM)
                canvas[ry * 480 + rx] = 0x39E7;
        }
    }
}

// ═══════════════════════════════════════════════
//   Touch handling, HUD, auto-cycle
// ═══════════════════════════════════════════════

static bool hud_needs_redraw = true;

void buzzer_tone(uint16_t f, uint16_t d) { Serial1.printf("BZ:%d:%d\n", f, d); }

void poll_touch() {
    static unsigned long lp = 0;
    if (millis() - lp < 50) return;
    lp = millis();
    int x, y;
    if (read_touch(&x, &y)) { touch_active = true; touch_x = x; touch_y = y; }
    else touch_active = false;
}

void handle_touch() {
    static bool prev = false;
    unsigned long now = millis();
    if (touch_active && !prev) { touch_start_time = now; touch_was_drag = false; }
    if (touch_active && now - touch_start_time > 80) {
        sim.touch_disturb(touch_x, touch_y, TOUCH_RADIUS, TOUCH_FORCE);
        touch_was_drag = true;
    }
    if (!touch_active && prev) {
        unsigned long dur = now - touch_start_time;
        if (dur > 1000) {
            sim.paused = !sim.paused;
            snprintf(status_text, sizeof(status_text), sim.paused ? "PAUSED" : "");
            status_expire = sim.paused ? 0 : 1;
            buzzer_tone(sim.paused ? 500 : 800, 100);
        } else if (!touch_was_drag && dur < 300) {
            if (now - last_tap_time < 400) {
                sim.randomize_rules(); uni_idx = random(NUM_NAMES); uni_gen++;
                last_universe_change = now;
                buzzer_tone(1200,40);delay(50);buzzer_tone(1600,40);delay(50);buzzer_tone(2000,60);
                snprintf(status_text, sizeof(status_text), "%s #%d", UNIVERSE_NAMES[uni_idx], uni_gen);
                status_expire = now + 3000;
                hud_needs_redraw = true;
            } else {
                sim.spawn_at(touch_x, touch_y, SPAWN_COUNT, random(NUM_SPECIES));
                buzzer_tone(600 + random(NUM_SPECIES) * 150, 30);
            }
            last_tap_time = now;
        }
    }
    prev = touch_active;
    if (status_expire > 0 && status_expire != 0 && now > status_expire) { status_text[0] = '\0'; status_expire = 0; }
}

void auto_cycle() {
    if (sim.paused) return;
    if (millis() - last_universe_change > AUTO_CYCLE_MS) {
        sim.randomize_rules(); uni_idx = random(NUM_NAMES); uni_gen++;
        last_universe_change = millis();
        snprintf(status_text, sizeof(status_text), "%s #%d", UNIVERSE_NAMES[uni_idx], uni_gen);
        status_expire = millis() + 2500;
        hud_needs_redraw = true;
    }
}

// ─── Canvas-native drawing helpers (no GFX API, no spinlock risk) ───

static void canvas_hline(int x, int y, int w, uint16_t c) {
    if (y < 0 || y >= 480) return;
    int x0 = max(0, x), x1 = min(479, x + w - 1);
    int row = y * 480;
    for (int i = x0; i <= x1; i++) canvas[row + i] = c;
}

static void canvas_vline(int x, int y, int h, uint16_t c) {
    if (x < 0 || x >= 480) return;
    for (int i = max(0, y); i <= min(479, y + h - 1); i++)
        canvas[i * 480 + x] = c;
}

static void canvas_fillrect(int x, int y, int w, int h, uint16_t c) {
    for (int dy = 0; dy < h; dy++) canvas_hline(x, y + dy, w, c);
}

static void canvas_dot(int cx, int cy, int r, uint16_t c) {
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++)
            if (dx*dx + dy*dy <= r*r) {
                int x = cx + dx, y = cy + dy;
                if (x >= 0 && x < 480 && y >= 0 && y < 480)
                    canvas[y * 480 + x] = c;
            }
}

// Minimal 5x7 font bitmaps for 0-9, A-Z, space, #, period, colon
// Each char is 5 columns, each column is 7-bit bitmask (LSB=top row)
#include <pgmspace.h>

// Use GFX's built-in font rendering but target the canvas buffer
// We do this by temporarily pointing GFX at our canvas... actually simpler:
// Just write text via GFX only during setup (splash), and for the HUD
// draw simple indicator shapes (dots, bars) directly into the canvas.
// Text in the border is drawn once at init and on universe change.

// (moved to top of HUD section)

// Draw the full border + text into canvas (called once, and on universe change)
void draw_hud_to_canvas() {
    // Clear top and bottom border areas in canvas
    canvas_fillrect(0, 0, 480, VP_TOP, 0x0000);
    canvas_fillrect(0, VP_BOTTOM, 480, 480 - VP_BOTTOM, 0x0000);
    // Left/right columns
    canvas_vline(0, VP_TOP, VP_H, 0x0000);
    canvas_vline(479, VP_TOP, VP_H, 0x0000);

    // White border around viewport
    canvas_hline(VP_LEFT - 1, VP_TOP - 1, VP_W + 2, 0xFFFF);
    canvas_hline(VP_LEFT - 1, VP_BOTTOM, VP_W + 2, 0xFFFF);
    canvas_vline(VP_LEFT - 1, VP_TOP, VP_H, 0xFFFF);
    canvas_vline(VP_RIGHT, VP_TOP, VP_H, 0xFFFF);

    // Species dots in top bar
    for (int s = 0; s < NUM_SPECIES; s++)
        canvas_dot(8 + s * 12, 7, 3, SPECIES_COLORS[s]);

    hud_needs_redraw = false;
}

// Update dynamic HUD elements (energy bar) — direct canvas writes, no GFX
void render_hud() {
    if (hud_needs_redraw) draw_hud_to_canvas();

    // Energy bar in top-right area (updates every frame, cheap)
    int bar_x = 390, bar_y = 3, bar_max = 80;
    int bw = constrain((int)(sim.energy * 25), 0, bar_max);
    uint16_t bc = (sim.energy > 2.0f) ? 0xF800 : (sim.energy > 0.5f) ? 0xFFE0 : 0x07E0;
    canvas_fillrect(bar_x, bar_y, bar_max, 5, 0x18E3);
    canvas_fillrect(bar_x, bar_y, bw, 5, bc);
}

void update_fps() {
    frame_count++;
    unsigned long now = millis();
    if (now - last_frame >= 1000) {
        fps = frame_count * 1000.0f / (now - last_frame);
        frame_count = 0; last_frame = now;
        ets_printf("fps=%d p=%d e=%d gen=%d\n", (int)fps, sim.count, (int)(sim.energy*10), uni_gen);
    }
}

// ═══════════════════════════════════════════════
//   SETUP
// ═══════════════════════════════════════════════

void setup() {
    Serial.begin(115200); delay(500);
    ets_printf("\n=== Particle Life v3 stable ===\n");
    Serial1.begin(115200, SERIAL_8N1, 20, 19);
    Wire.begin(I2C_SDA, I2C_SCL, 100000);

    pca_out(PCA_TP_RST);
    pca_bit(PCA_TP_RST, false); delay(5);
    pca_bit(PCA_TP_RST, true); delay(10);

    rgbpanel = new Arduino_ESP32RGBPanel(
        LCD_DE, LCD_VSYNC, LCD_HSYNC, LCD_PCLK,
        LCD_R0, LCD_R1, LCD_R2, LCD_R3, LCD_R4,
        LCD_G0, LCD_G1, LCD_G2, LCD_G3, LCD_G4, LCD_G5,
        LCD_B0, LCD_B1, LCD_B2, LCD_B3, LCD_B4,
        0, 10, 8, 50, 0, 10, 8, 20,
        0, 14000000, false, 0, 0, 480 * 20);

    gfx = new Arduino_RGB_Display(480, 480, rgbpanel, 0, true, nullptr, -1, nullptr, 0);
    gfx->begin();
    gfx->fillScreen(0x0000);

    st7701s_init();
    pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, HIGH);

    // Separate canvas in PSRAM (safe — DMA only touches the RGB framebuffer)
    canvas = (uint16_t *)ps_malloc(480 * 480 * sizeof(uint16_t));
    if (!canvas) { ets_printf("FATAL: no PSRAM\n"); while(1) delay(1000); }
    memset(canvas, 0, 480 * 480 * sizeof(uint16_t));

    sim.init();
    uni_idx = random(NUM_NAMES);
    last_universe_change = millis();

    // Boot splash via GFX (safe during setup, before loop starts)
    gfx->setTextColor(0xFFFF); gfx->setTextSize(3);
    gfx->setCursor(55, 160); gfx->print("PARTICLE LIFE");
    gfx->setTextSize(1); gfx->setTextColor(0x7BEF);
    gfx->setCursor(155, 210); gfx->print("v3 - optimized");
    gfx->setCursor(80, 245); gfx->print("Tap=spawn  Drag=push  2xTap=reroll");
    gfx->setCursor(100, 270); gfx->print("Long press=pause  Auto-cycles 45s");
    delay(2500);

    // Draw the persistent border frame into canvas (stays forever)
    draw_hud_to_canvas();

    buzzer_tone(800, 60); delay(80); buzzer_tone(1200, 60); delay(80); buzzer_tone(1600, 100);
    ets_printf("=== READY ===\n");
    last_frame = millis();
}

// ═══════════════════════════════════════════════
//   MAIN LOOP
// ═══════════════════════════════════════════════

#define BLIT_H 120  // Bigger strips = fewer blit calls

void loop() {
    sim.update();
    render_particles();

    // Blit canvas to display via GFX API (thread-safe with bounce buffer)
    for (int y = 0; y < 480; y += BLIT_H) {
        int h = min((int)BLIT_H, 480 - y);
        gfx->draw16bitRGBBitmap(0, y, &canvas[y * 480], 480, h);
    }

    render_hud();
    poll_touch();
    handle_touch();
    auto_cycle();
    update_fps();
}
