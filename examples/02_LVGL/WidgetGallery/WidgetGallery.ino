// WidgetGallery - every LVGL widget that fits this screen, one per page
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM), PSRAM = OPI PSRAM
// Setup guide: see ../../01_Basics/README.md
// Library: Lonely Binary LVGL (it brings Lonely Binary Display with it)
//
//   UP / DOWN   turn the page
//   press in    try the widget: the wheel now works the widget itself
//   hold        stop trying, and turn pages again
//
// The pages are in pages.h. Each one is a short function, so you can copy the
// widget you need into your own sketch.
//
// How the wheel gets into LVGL: LVGL knows an input called an "encoder", which
// turns left and right and can be pressed. That is what our wheel is. See
// readEncoder() below.

#include "jogdeck.h"
#include <LonelyBinaryLVGL.h>

LB_Display display(LB_NARROW_225);

#include "pages.h"

lv_group_t *group;             // the widgets the wheel can reach on this page
lv_obj_t   *title, *hint, *body = nullptr;
int         page = 0;
bool        trying = false;

int      wheelSteps = 0;       // turns LVGL has not seen yet
uint32_t pressUntil = 0;       // LVGL sees "pressed" until this time

// LVGL calls this to ask what the wheel did
void readEncoder(lv_indev_t *, lv_indev_data_t *data) {
    data->enc_diff = wheelSteps;
    wheelSteps = 0;
    data->state = (int32_t)(pressUntil - millis()) > 0 ? LV_INDEV_STATE_PRESSED
                                                       : LV_INDEV_STATE_RELEASED;
}

void showHint() {
    const Page &p = pages[page];
    const char *text = "";
    if (p.canTry) text = trying ? "hold to leave" : "press to try";
    lv_label_set_text_fmt(hint, "%s   %d/%d", text, page + 1, PAGE_COUNT);
    lv_obj_set_style_text_color(hint, trying ? LB_Style::warn : LB_Style::muted, 0);
}

void openPage(int number) {
    page = (number + PAGE_COUNT) % PAGE_COUNT;
    trying = false;

    if (body) lv_obj_delete(body);          // takes everything on the page with it
    lv_group_remove_all_objs(group);

    // An empty, invisible box under the title. The page fills it.
    body = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, 284, 56);
    lv_obj_align(body, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLLABLE);

    lv_group_set_editing(group, false);
    lv_label_set_text(title, pages[page].name);
    pages[page].build(body);

    // New widgets join the group by themselves, and LVGL puts the focus ring
    // on the first one. Take it off until you press to try.
    lv_obj_t *first = lv_group_get_focused(group);
    if (first) lv_obj_remove_state(first, (lv_state_t)(LV_STATE_FOCUSED | LV_STATE_FOCUS_KEY));
    showHint();
}

void startTrying() {
    lv_obj_t *first = lv_group_get_focused(group);
    if (!first) return;
    trying = true;
    lv_obj_add_state(first, (lv_state_t)(LV_STATE_FOCUSED | LV_STATE_FOCUS_KEY));
    // With one widget on the page the wheel changes its value straight away.
    // With several, the wheel moves between them and a press picks one.
    lv_group_set_editing(group, lv_group_get_obj_count(group) == 1);
    showHint();
}

// In a list, UP means the line above: one step back. But on a slider, UP has
// to mean more, and a step of 5 gets you there sooner.
void turnWheel(int direction) {
    lv_obj_t *now = lv_group_get_focused(group);
    bool sliding = now && (lv_obj_check_type(now, &lv_slider_class) || lv_obj_check_type(now, &lv_arc_class));
    if (sliding)                                              wheelSteps -= direction * 5;
    else if (now && lv_obj_check_type(now, &lv_spinbox_class)) wheelSteps -= direction;
    else                                                      wheelSteps += direction;
}

void setup() {
    Serial.begin(115200);
    if (!startDisplay(display) || !LB_LVGL.begin(display)) return;

    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    title = lv_label_create(screen);
    lv_obj_set_style_text_color(title, LB_Style::accent, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 6, 1);
    hint = lv_label_create(screen);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_RIGHT, -6, 4);

    group = lv_group_create();
    lv_group_set_default(group);
    lv_indev_t *wheel = lv_indev_create();
    lv_indev_set_type(wheel, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(wheel, readEncoder);
    lv_indev_set_group(wheel, group);

    openPage(0);
}

void loop() {
    JogEvent e = readJog();

    if (trying) {
        if (e == JOG_UP)     turnWheel(-1);
        if (e == JOG_DOWN)   turnWheel(+1);
        if (e == JOG_CENTER) pressUntil = millis() + 80;
        if (e == JOG_HOLD)   openPage(page);          // start the page afresh
    } else {
        if (e == JOG_UP)     openPage(page - 1);
        if (e == JOG_DOWN)   openPage(page + 1);
        if (e == JOG_CENTER) startTrying();
    }
    LB_LVGL.loop();
    delay(2);
}
