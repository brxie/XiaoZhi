/* Board-local face renderer. Draw directly into LVGL's layer: no canvas tiles. */
#include "lvgl_kawaii_face.h"

#include <math.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_lvgl_port.h"
#endif

typedef struct {
    float left, right, smile, opening, brow_left, brow_right;
} face_pose_t;

static struct {
    lv_obj_t* obj;
    lv_timer_t* timer;
    face_config_t config;
    face_emotion_t emotion;
    face_pose_t pose, target;
    float gaze_x, gaze_y, gaze_target_x, gaze_target_y;
    float talk;
    uint32_t last_tick, next_blink, blink_start, next_glance;
    uint32_t random;
    bool blinking, speaking, listening;
} face;

static void (*lock_fn)(void);
static void (*unlock_fn)(void);

static void lock_face(void) {
    if (lock_fn)
        lock_fn();
#ifdef ESP_PLATFORM
    else
        lvgl_port_lock(0);
#endif
}

static void unlock_face(void) {
    if (unlock_fn)
        unlock_fn();
#ifdef ESP_PLATFORM
    else
        lvgl_port_unlock();
#endif
}

static float clamp(float x, float lo, float hi) { return fminf(hi, fmaxf(lo, x)); }
static float ease(float x) {
    x = clamp(x, 0, 1);
    return x * x * (3 - 2 * x);
}
static float approach(float value, float target, float a) { return value + (target - value) * a; }
static uint32_t random_next(void) {
    face.random ^= face.random << 13;
    face.random ^= face.random >> 17;
    face.random ^= face.random << 5;
    return face.random;
}

static face_pose_t pose_for(face_emotion_t emotion) {
    face_pose_t p = {1, 1, 0.35f, 0, 0, 0};
    switch (emotion) {
        case FACE_HAPPY:
            p = (face_pose_t){.88f, .88f, .9f, .15f, -.1f, -.1f};
            break;
        case FACE_EXCITED:
            p = (face_pose_t){1.08f, 1.08f, 1, .6f, -.2f, -.2f};
            break;
        case FACE_SAD:
        case FACE_CRY:
            p = (face_pose_t){.7f, .7f, -.65f, 0, -.45f, .45f};
            break;
        case FACE_ANGRY:
            p = (face_pose_t){.65f, .65f, -.45f, 0, .55f, -.55f};
            break;
        case FACE_SURPRISED:
            p = (face_pose_t){1.15f, 1.15f, 0, .9f, -.3f, -.3f};
            break;
        case FACE_SLEEPY:
            p = (face_pose_t){.35f, .35f, .1f, 0, .05f, .05f};
            break;
        case FACE_WINK:
            p = (face_pose_t){.9f, .02f, .8f, 0, -.1f, -.2f};
            break;
        case FACE_LOVE:
            p = (face_pose_t){.8f, .8f, .95f, .12f, -.12f, -.12f};
            break;
        case FACE_PLAYFUL:
        case FACE_SILLY:
            p = (face_pose_t){.92f, .78f, .8f, .3f, -.15f, .1f};
            break;
        case FACE_SMIRK:
        case FACE_COOL:
            p = (face_pose_t){.72f, .65f, .6f, 0, -.25f, .1f};
            break;
        case FACE_WORRIED:
        case FACE_CONFUSED:
            p = (face_pose_t){.8f, .93f, -.1f, 0, -.4f, .25f};
            break;
        case FACE_WORKING_HARD:
            p = (face_pose_t){.85f, .85f, .05f, 0, -.25f, .1f};
            break;
        default:
            break;
    }
    return p;
}

static void rounded(lv_layer_t* layer, float x, float y, float w, float h, uint32_t color,
                    lv_opa_t opacity) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(color);
    d.bg_opa = opacity;
    d.radius = LV_RADIUS_CIRCLE;
    d.border_width = 0;
    lv_area_t a = {(int32_t)lroundf(x - w / 2), (int32_t)lroundf(y - h / 2),
                   (int32_t)lroundf(x + w / 2), (int32_t)lroundf(y + h / 2)};
    lv_draw_rect(layer, &d, &a);
}

static void stroke(lv_layer_t* layer, float x1, float y1, float x2, float y2, float width,
                   uint32_t color, lv_opa_t opacity) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1 = (lv_point_precise_t){(int32_t)lroundf(x1), (int32_t)lroundf(y1)};
    d.p2 = (lv_point_precise_t){(int32_t)lroundf(x2), (int32_t)lroundf(y2)};
    d.width = (int32_t)fmaxf(1, roundf(width));
    d.color = lv_color_hex(color);
    d.opa = opacity;
    d.round_start = d.round_end = 1;
    lv_draw_line(layer, &d);
}

static void curve(lv_layer_t* layer, float x, float y, float width, float bend, float thickness,
                  uint32_t color) {
    float old_x = x - width / 2, old_y = y;
    for (int i = 1; i <= 24; ++i) {
        float u = -1 + i / 12.0f;
        float next_x = x + width * u / 2;
        float next_y = y + bend * (1 - u * u);
        stroke(layer, old_x, old_y, next_x, next_y, thickness, color, LV_OPA_COVER);
        old_x = next_x;
        old_y = next_y;
    }
}

static float blink_openness(uint32_t now) {
    if (!face.blinking)
        return 1;
    uint32_t elapsed = now - face.blink_start;
    if (elapsed < 55)
        return 1 - ease(elapsed / 55.0f);
    if (elapsed < 85)
        return 0;
    return ease((elapsed - 85) / 135.0f);
}

static void draw_eye(lv_layer_t* layer, float x, float y, float scale, float openness, float brow,
                     bool left, float blink) {
    float eye_w = 110 * scale;
    float eye_h = fmaxf(5, 132 * scale * openness * blink);
    if (eye_h < 16 * scale) {
        curve(layer, x, y, eye_w, -8 * scale, 6 * scale, 0xDDF8FF);
        return;
    }
    // Soft rim and bright sclera, with the same black surroundings as the screen.
    rounded(layer, x, y, eye_w + 6 * scale, eye_h + 6 * scale, 0x103044, LV_OPA_COVER);
    rounded(layer, x, y, eye_w, eye_h, 0xDDF8FF, LV_OPA_COVER);
    float gx = face.gaze_x * scale;
    float gy = face.gaze_y * scale;
    float iris_h = fminf(eye_h - 10 * scale, 85 * scale);
    float iris_y = y + clamp(gy, -(eye_h - iris_h) / 2, (eye_h - iris_h) / 2);
    float iris_x = x + clamp(gx, -18 * scale, 18 * scale);
    rounded(layer, iris_x, iris_y, 64 * scale, iris_h, 0x229EC0, LV_OPA_COVER);
    rounded(layer, iris_x, iris_y - 4 * scale, 46 * scale, fmaxf(4 * scale, iris_h - 12 * scale),
            0x37CEE0, LV_OPA_COVER);
    rounded(layer, iris_x + 2 * scale, iris_y + 2 * scale, 28 * scale,
            fmaxf(4 * scale, iris_h * .72f), 0x071019, LV_OPA_COVER);
    if (eye_h > 46 * scale) {
        rounded(layer, iris_x - 12 * scale, iris_y - iris_h * .24f, 15 * scale, 18 * scale,
                0xFFFFFF, LV_OPA_COVER);
        rounded(layer, iris_x + 15 * scale, iris_y + iris_h * .23f, 6 * scale, 7 * scale, 0xC4F9FF,
                LV_OPA_COVER);
    }
    float eyebrow_y = y - 94 * scale;
    float previous_x = x - 40 * scale;
    float previous_y = eyebrow_y - brow * 16 * scale;
    for (int i = 1; i <= 16; ++i) {
        float u = -1 + i / 8.0f;
        float nx = x + u * 40 * scale;
        float ny = eyebrow_y - 8 * scale * (1 - u * u) + brow * u * 16 * scale;
        stroke(layer, previous_x, previous_y, nx, ny, 4 * scale, 0x698594, LV_OPA_COVER);
        previous_x = nx;
        previous_y = ny;
    }
    if (face.emotion == FACE_LOVE || face.emotion == FACE_HAPPY) {
        rounded(layer, x + (left ? -12 : 12) * scale, y + 86 * scale, 34 * scale, 8 * scale,
                0x442235, LV_OPA_COVER);
    }
}

static void draw_mouth(lv_layer_t* layer, float x, float y, float scale, float opening) {
    float width = (68 + 21 * fabsf(face.pose.smile)) * scale;
    float bend = face.pose.smile * 20 * scale;
    if (opening < .08f) {
        curve(layer, x, y, width, bend, 5 * scale, 0xCBEFF5);
        return;
    }
    float depth = (8 + 43 * opening) * scale;
    float top_bend = bend * .32f;
    // Fill a curved lip contour instead of a rectangle.
    lv_point_precise_t points[50];
    for (int i = 0; i <= 24; ++i) {
        float u = -1 + i / 12.0f;
        float arc = 1 - u * u;
        points[i] = (lv_point_precise_t){(int32_t)lroundf(x + width * u / 2),
                                         (int32_t)lroundf(y + top_bend * arc)};
        points[49 - i] = (lv_point_precise_t){(int32_t)lroundf(x + width * u / 2),
                                              (int32_t)lroundf(y + (top_bend + depth) * arc)};
    }
    lv_draw_triangle_dsc_t triangle;
    lv_draw_triangle_dsc_init(&triangle);
    triangle.color = lv_color_hex(0x17323D);
    triangle.opa = LV_OPA_COVER;
    triangle.p[0] =
        (lv_point_precise_t){(int32_t)lroundf(x), (int32_t)lroundf(y + top_bend + depth / 2)};
    for (int i = 0; i < 50; ++i) {
        triangle.p[1] = points[i];
        triangle.p[2] = points[(i + 1) % 50];
        lv_draw_triangle(layer, &triangle);
    }
    for (int i = 0; i < 50; ++i) {
        lv_point_precise_t p = points[i], q = points[(i + 1) % 50];
        stroke(layer, p.x, p.y, q.x, q.y, 4 * scale, 0xCBEFF5, LV_OPA_COVER);
    }
    if (opening > .35f) {
        curve(layer, x, y + top_bend + depth * .68f, width * .32f, -3 * scale, 5 * scale, 0xB67A8A);
    }
}

static void draw_face(lv_event_t* event) {
    lv_layer_t* layer = lv_event_get_layer(event);
    lv_area_t bounds;
    lv_obj_get_coords(face.obj, &bounds);
    float size = (float)lv_area_get_width(&bounds);
    float scale = size / 480.0f;
    float t = lv_tick_get() / 1000.0f;
    float shift_x = face.gaze_x * .14f * scale;
    float shift_y = sinf(t * 1.7f) * 1.5f * scale + face.gaze_y * .08f * scale;
    float x = bounds.x1 + size / 2 + shift_x;
    float y = bounds.y1 + size * .415f + shift_y;
    float blink = blink_openness(lv_tick_get());
    float attention = face.listening ? .06f : 0;
    draw_eye(layer, x - 91 * scale, y, scale, face.pose.left + attention, face.pose.brow_left, true,
             blink);
    draw_eye(layer, x + 91 * scale, y, scale, face.pose.right + attention, face.pose.brow_right,
             false, blink);
    draw_mouth(layer, x, bounds.y1 + size * .65f + shift_y, scale,
               fmaxf(face.pose.opening, face.talk));
}

static void invalidate_face(void) {
    if (!face.obj)
        return;
    lv_area_t a;
    lv_obj_get_coords(face.obj, &a);
    int32_t size = lv_area_get_width(&a);
    a.x1 += size / 12;
    a.x2 -= size / 12;
    a.y1 += size / 6;
    a.y2 -= size / 5;
    lv_obj_invalidate_area(face.obj, &a);
}

static void tick(lv_timer_t* timer) {
    (void)timer;
    uint32_t now = lv_tick_get();
    float dt = fminf((float)(now - face.last_tick), 100);
    face.last_tick = now;
    float alpha = 1 - expf(-dt / 145.0f);
#define EASE_FIELD(field) face.pose.field = approach(face.pose.field, face.target.field, alpha)
    EASE_FIELD(left);
    EASE_FIELD(right);
    EASE_FIELD(smile);
    EASE_FIELD(opening);
    EASE_FIELD(brow_left);
    EASE_FIELD(brow_right);
#undef EASE_FIELD
    if (face.blinking && now - face.blink_start >= 220)
        face.blinking = false;
    if (!face.blinking && face.config.auto_blink && (int32_t)(now - face.next_blink) >= 0) {
        face.blinking = true;
        face.blink_start = now;
        uint32_t base = face.config.blink_interval ? face.config.blink_interval : 3500;
        face.next_blink = now + base * 2 / 3 + random_next() % (base + 1);
    }
    if ((int32_t)(now - face.next_glance) >= 0) {
        face.next_glance = now + 1900 + random_next() % 2700;
        bool centered = random_next() % 3 != 0 || face.listening;
        face.gaze_target_x = centered ? 0 : (int)(random_next() % 29) - 14;
        face.gaze_target_y = centered ? 0 : (int)(random_next() % 13) - 6;
        if (face.emotion == FACE_WORKING_HARD) {
            face.gaze_target_x = 12;
            face.gaze_target_y = -10;
        }
    }
    float gaze_alpha = 1 - expf(-dt / 120.0f);
    face.gaze_x = approach(face.gaze_x, face.gaze_target_x, gaze_alpha);
    face.gaze_y = approach(face.gaze_y, face.gaze_target_y, gaze_alpha);
    float t = now / 1000.0f;
    float speech_shape =
        .12f + .72f * powf(fmaxf(0, sinf(t * 18) * .68f + sinf(t * 31 + 1) * .32f), .8f);
    face.talk = approach(face.talk, face.speaking ? speech_shape : 0, 1 - expf(-dt / 55.0f));
    invalidate_face();
}

static void on_delete(lv_event_t* event) {
    (void)event;
    if (face.timer)
        lv_timer_delete(face.timer);
    memset(&face, 0, sizeof(face));
}

esp_err_t face_animation_init(face_config_t* config) {
    if (face.obj)
        return ESP_OK;
    lock_face();
    face.config = config ? *config : (face_config_t){NULL, 33, 3500, true};
    lv_obj_t* parent = face.config.parent ? face.config.parent : lv_screen_active();
    lv_obj_update_layout(parent);
    int32_t size = LV_MIN(lv_obj_get_width(parent), lv_obj_get_height(parent));
    face.obj = lv_obj_create(parent);
    lv_obj_remove_style_all(face.obj);
    lv_obj_set_size(face.obj, size, size);
    lv_obj_center(face.obj);
    lv_obj_remove_flag(face.obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(face.obj, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(face.obj, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(face.obj, draw_face, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(face.obj, on_delete, LV_EVENT_DELETE, NULL);
    face.pose = face.target = pose_for(FACE_NEUTRAL);
    face.emotion = FACE_NEUTRAL;
    face.last_tick = lv_tick_get();
    face.random = face.last_tick ^ 0xA32F7715U;
    face.next_blink = face.last_tick + 2400;
    face.next_glance = face.last_tick + 1800;
    face.timer =
        lv_timer_create(tick, face.config.animation_speed ? face.config.animation_speed : 33, NULL);
    unlock_face();
    return ESP_OK;
}

void face_set_lvgl_lock_fns(void (*lock)(void), void (*unlock)(void)) {
    lock_fn = lock;
    unlock_fn = unlock;
}
void face_set_emotion(face_emotion_t emotion, bool smooth) {
    if (!face.obj || emotion >= FACE_EMOTION_COUNT)
        return;
    lock_face();
    if (emotion == FACE_BLINK) {
        face.blinking = true;
        face.blink_start = lv_tick_get();
    } else {
        face.emotion = emotion;
        face.target = pose_for(emotion);
        if (!smooth)
            face.pose = face.target;
    }
    invalidate_face();
    unlock_face();
}
face_emotion_t face_get_emotion(void) { return face.emotion; }
void face_animation_update(void) {
    if (face.obj) {
        lock_face();
        tick(NULL);
        unlock_face();
    }
}
void face_set_eye_openness(uint8_t left, uint8_t right) {
    lock_face();
    face.target.left = clamp(left / 100.0f, 0, 1);
    face.target.right = clamp(right / 100.0f, 0, 1);
    unlock_face();
}
void face_set_mouth_shape(int8_t value) {
    lock_face();
    face.target.smile = clamp(value / 100.0f, -1, 1);
    unlock_face();
}
void face_set_auto_blink(bool enable) {
    lock_face();
    face.config.auto_blink = enable;
    unlock_face();
}
void face_trigger_blink(void) { face_set_emotion(FACE_BLINK, true); }
void face_set_speaking(bool speaking) {
    lock_face();
    face.speaking = speaking;
    unlock_face();
}
void face_set_listening(bool listening) {
    lock_face();
    face.listening = listening;
    unlock_face();
}
void face_set_position(int16_t x, int16_t y) {
    if (face.obj) {
        lock_face();
        lv_obj_set_pos(face.obj, x, y);
        unlock_face();
    }
}
lv_obj_t* face_get_container(void) { return face.obj; }
void face_animation_deinit(void) {
    if (face.obj) {
        lock_face();
        lv_obj_delete(face.obj);
        unlock_face();
    }
}
