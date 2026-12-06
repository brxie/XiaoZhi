#include "lvgl_kawaii_face.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t clock_ms;
static uint16_t pixels[480 * 480];
static uint16_t draw_buffer[480 * 480];
static uint32_t clock_now(void) { return clock_ms; }
static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *map) {
    uint16_t *src = (uint16_t *)map;
    for (int y = area->y1; y <= area->y2; ++y) {
        memcpy(&pixels[y * 480 + area->x1], src, (area->x2 - area->x1 + 1) * 2);
        src += area->x2 - area->x1 + 1;
    }
    lv_display_flush_ready(display);
}
static void save(const char *dir, int frame) {
    char name[1024];
    snprintf(name, sizeof(name), "%s/frame-%03d.ppm", dir, frame);
    FILE *f = fopen(name, "wb");
    if (!f) exit(2);
    fprintf(f, "P6\n480 480\n255\n");
    for (int i = 0; i < 480 * 480; ++i) {
        uint16_t p = pixels[i];
        unsigned char rgb[3] = {((p >> 11) & 31) * 255 / 31,
                                ((p >> 5) & 63) * 255 / 63, (p & 31) * 255 / 31};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    lv_init();
    lv_tick_set_cb(clock_now);
    lv_display_t *display = lv_display_create(480, 480);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw_buffer, NULL, sizeof(draw_buffer), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, flush);
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_black(), 0);
    face_config_t cfg = {lv_screen_active(), 33, 3500, true};
    if (face_animation_init(&cfg) != ESP_OK) return 3;
    for (int frame = 0; frame < 210; ++frame) {
        if (frame == 30) face_set_listening(true);
        if (frame == 60) { face_set_listening(false); face_set_speaking(true); face_set_emotion(FACE_HAPPY, true); }
        if (frame == 105) { face_set_speaking(false); face_set_emotion(FACE_CONFUSED, true); }
        if (frame == 145) face_set_emotion(FACE_SLEEPY, true);
        if (frame == 175) face_set_emotion(FACE_NEUTRAL, true);
        clock_ms = frame * 33;
        lv_timer_handler();
        lv_refr_now(display);
        save(argv[1], frame);
    }
    face_animation_deinit();
    lv_deinit();
    return 0;
}
