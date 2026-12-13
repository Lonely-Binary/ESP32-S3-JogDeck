// pages.h - the pages of the gallery, one LVGL widget each
//
// Every page is a function that gets `body`, an empty box of 284 x 56 pixels,
// and puts widgets in it. To add a page, write a function and add a line to
// the table at the end.

#pragma once

// ---- small helpers ---------------------------------------------------------

// Run `callback` every `ms` milliseconds for as long as `obj` exists
inline void stopTimer(lv_event_t *e) {
    lv_timer_delete((lv_timer_t *)lv_event_get_user_data(e));
}
inline void every(lv_obj_t *obj, uint32_t ms, lv_timer_cb_t callback) {
    lv_timer_t *timer = lv_timer_create(callback, ms, obj);
    lv_obj_add_event_cb(obj, stopTimer, LV_EVENT_DELETE, timer);
}
inline lv_obj_t *timerObj(lv_timer_t *t) { return (lv_obj_t *)lv_timer_get_user_data(t); }

// A plain label at a fixed place
inline lv_obj_t *text(lv_obj_t *parent, const char *s, const lv_font_t *font, int x, int y) {
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, s);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, x, y);
    return label;
}

// Keeps a label showing the number of a slider, arc, ... next to it
inline lv_obj_t *valueLabel(lv_obj_t *parent, const char *s) {
    lv_obj_t *label = text(parent, s, &lv_font_montserrat_24, 0, 0);
    lv_obj_align(label, LV_ALIGN_RIGHT_MID, -12, 0);
    return label;
}

// ---- showing things --------------------------------------------------------

inline void pageLabel(lv_obj_t *body) {
    text(body, "12 px", &lv_font_montserrat_12, 8, 0);
    text(body, "20 px", &lv_font_montserrat_20, 56, 0);
    text(body, "32 px", &lv_font_montserrat_32, 126, 0);
    lv_obj_t *icons = text(body, LV_SYMBOL_WIFI " " LV_SYMBOL_BELL, &lv_font_montserrat_20, 226, 0);
    lv_obj_set_style_text_color(icons, LB_Style::accent, 0);
}

inline void pageScrollingText(lv_obj_t *body) {
    lv_obj_t *label = text(body, "A line that is too long for the screen can scroll round and round by itself.     ",
                           &lv_font_montserrat_24, 0, 0);
    lv_obj_set_width(label, 284);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
}

inline void pageSpan(lv_obj_t *body) {
    lv_obj_t *group = lv_spangroup_create(body);
    lv_obj_set_width(group, 268);
    lv_obj_center(group);
    const char      *words[]  = {"Several ", "colours ", "and ", "sizes ", "in one text"};
    const lv_color_t colors[] = {LB_Style::text, LB_Style::accent, LB_Style::muted, LB_Style::warn, LB_Style::text};
    const lv_font_t *fonts[]  = {&lv_font_montserrat_14, &lv_font_montserrat_20, &lv_font_montserrat_14,
                                 &lv_font_montserrat_26, &lv_font_montserrat_14};
    for (int i = 0; i < 5; i++) {
        lv_span_t *span = lv_spangroup_add_span(group);
        lv_span_set_text(span, words[i]);
        lv_style_set_text_color(lv_span_get_style(span), colors[i]);
        lv_style_set_text_font(lv_span_get_style(span), fonts[i]);
    }
    lv_spangroup_refresh(group);
}

inline void pageBar(lv_obj_t *body) {
    lv_obj_t *bar = lv_bar_create(body);
    lv_obj_set_size(bar, 190, 16);
    lv_obj_align(bar, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_t *label = valueLabel(body, "0%");
    lv_obj_set_user_data(bar, label);
    every(bar, 50, [](lv_timer_t *t) {
        lv_obj_t *bar = timerObj(t);
        int v = (lv_bar_get_value(bar) + 1) % 101;
        lv_bar_set_value(bar, v, LV_ANIM_OFF);
        lv_label_set_text_fmt((lv_obj_t *)lv_obj_get_user_data(bar), "%d%%", v);
    });
}

inline void pageLed(lv_obj_t *body) {
    const lv_color_t colors[] = {LB_Style::ok, LB_Style::warn, LB_Style::crit, LB_Style::accent};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *led = lv_led_create(body);
        lv_obj_set_size(led, 24, 24);
        lv_obj_align(led, LV_ALIGN_LEFT_MID, 34 + i * 64, 0);
        lv_led_set_color(led, colors[i]);
        every(led, 400 + i * 150, [](lv_timer_t *t) { lv_led_toggle(timerObj(t)); });
    }
}

inline void pageSpinner(lv_obj_t *body) {
    lv_obj_t *spinner = lv_spinner_create(body);
    lv_spinner_set_anim_params(spinner, 1000, 200);
    lv_obj_set_size(spinner, 44, 44);
    lv_obj_set_style_arc_width(spinner, 6, LV_PART_MAIN);
    lv_obj_set_style_arc_width(spinner, 6, LV_PART_INDICATOR);
    lv_obj_align(spinner, LV_ALIGN_LEFT_MID, 60, 0);
    text(body, "Please wait...", &lv_font_montserrat_18, 120, 0);
}

inline void pageLineChart(lv_obj_t *body) {
    lv_obj_t *chart = lv_chart_create(body);
    lv_obj_set_size(chart, 272, 52);
    lv_obj_center(chart);
    lv_obj_set_style_pad_all(chart, 3, 0);
    lv_obj_set_style_size(chart, 0, 0, LV_PART_INDICATOR);     // no dots on the line
    lv_chart_set_div_line_count(chart, 3, 0);
    lv_chart_set_point_count(chart, 80);
    lv_chart_set_update_mode(chart, LV_CHART_UPDATE_MODE_SHIFT);
    lv_chart_series_t *line = lv_chart_add_series(chart, LB_Style::accent, LV_CHART_AXIS_PRIMARY_Y);
    for (int i = 0; i < 80; i++) lv_chart_set_next_value(chart, line, 50 + 35 * sinf(i * 0.15f));
    every(chart, 60, [](lv_timer_t *t) {
        static int i = 80;
        lv_obj_t *chart = timerObj(t);
        lv_chart_set_next_value(chart, lv_chart_get_series_next(chart, nullptr),
                                50 + 35 * sinf(i * 0.15f) + (int)random(-5, 6));
        i++;
    });
}

inline void pageBarChart(lv_obj_t *body) {
    lv_obj_t *chart = lv_chart_create(body);
    lv_obj_set_size(chart, 272, 52);
    lv_obj_center(chart);
    lv_obj_set_style_pad_all(chart, 3, 0);
    lv_obj_set_style_pad_column(chart, 5, 0);
    lv_chart_set_type(chart, LV_CHART_TYPE_BAR);
    lv_chart_set_div_line_count(chart, 0, 0);
    lv_chart_set_point_count(chart, 14);
    lv_chart_series_t *bars = lv_chart_add_series(chart, LB_Style::warn, LV_CHART_AXIS_PRIMARY_Y);
    for (int i = 0; i < 14; i++) lv_chart_set_next_value(chart, bars, 20 + random(0, 75));
}

inline void pageScale(lv_obj_t *body) {
    lv_obj_t *scale = lv_scale_create(body);
    lv_scale_set_mode(scale, LV_SCALE_MODE_HORIZONTAL_BOTTOM);
    lv_obj_set_size(scale, 250, 30);
    lv_obj_align(scale, LV_ALIGN_TOP_MID, 0, 20);
    lv_scale_set_range(scale, 0, 100);
    lv_scale_set_total_tick_count(scale, 21);
    lv_scale_set_major_tick_every(scale, 5);
    lv_obj_set_style_text_font(scale, &lv_font_montserrat_12, 0);

    // The pointer is an ordinary label that we move along the scale
    lv_obj_t *pointer = lv_label_create(body);
    lv_label_set_text(pointer, LV_SYMBOL_DOWN);
    lv_obj_set_style_text_color(pointer, LB_Style::crit, 0);
    every(pointer, 30, [](lv_timer_t *t) {
        int v = 125 + 120 * sinf(millis() / 900.0f);
        lv_obj_align(timerObj(t), LV_ALIGN_TOP_LEFT, 17 + v - 7, 2);
    });
}

inline void pageTable(lv_obj_t *body) {
    lv_obj_t *table = lv_table_create(body);
    lv_obj_remove_flag(table, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_ver(table, 1, LV_PART_ITEMS);
    lv_obj_set_style_pad_hor(table, 8, LV_PART_ITEMS);
    lv_obj_set_style_text_font(table, &lv_font_montserrat_12, LV_PART_ITEMS);
    const char *cells[3][3] = {{"Part", "Pin", "Talks"}, {"Wheel up", "1", "HIGH"}, {"Screen light", "8", "PWM"}};
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++) lv_table_set_cell_value(table, r, c, cells[r][c]);
    lv_table_set_column_width(table, 0, 120);
    lv_table_set_column_width(table, 1, 70);
    lv_table_set_column_width(table, 2, 82);
    lv_obj_center(table);
}

inline void pageLine(lv_obj_t *body) {
    // LVGL keeps a pointer to the points, so they must be static
    static const lv_point_precise_t heartbeat[] = {
        {0, 26}, {50, 26}, {60, 18}, {70, 26}, {88, 26}, {96, 44}, {108, 2}, {120, 40},
        {128, 26}, {150, 26}, {164, 14}, {178, 26}, {260, 26}};
    lv_obj_t *line = lv_line_create(body);
    lv_line_set_points(line, heartbeat, 13);
    lv_obj_set_style_line_width(line, 3, 0);
    lv_obj_set_style_line_rounded(line, true, 0);
    lv_obj_set_style_line_color(line, LB_Style::ok, 0);
    lv_obj_center(line);
}

// A picture we calculate ourselves. Returns the canvas it is drawn on.
inline lv_obj_t *drawSunset(lv_obj_t *parent, int w, int h) {
    static uint16_t pixels[260 * 48];
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, pixels, w, h, LV_COLOR_FORMAT_RGB565);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            lv_color_t c = lv_color_make(40 + 200 * y / h, 30 + 70 * y / h, 110 - 60 * y / h);
            int dx = x - w / 2, dy = y - h * 2 / 3;
            if (dx * dx + dy * dy < h * h / 6) c = lv_color_make(255, 210, 90);
            if (y > h * 2 / 3) c = lv_color_make(10, 40 + (x / 6 + y) % 5 * 8, 70);
            lv_canvas_set_px(canvas, x, y, c, LV_OPA_COVER);
        }
    return canvas;
}

inline void pageCanvas(lv_obj_t *body) {
    lv_obj_center(drawSunset(body, 260, 48));
}

inline void pageImage(lv_obj_t *body) {
    // An image needs a source: here the canvas, kept hidden
    lv_obj_t *canvas = drawSunset(body, 44, 44);
    lv_obj_add_flag(canvas, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < 3; i++) {
        lv_obj_t *image = lv_image_create(body);
        lv_image_set_src(image, lv_canvas_get_image(canvas));
        lv_obj_align(image, LV_ALIGN_LEFT_MID, 34 + i * 86, 0);
        if (i == 1) lv_image_set_scale(image, 160);                       // 256 = full size
        if (i == 2) every(image, 30, [](lv_timer_t *t) {                  // 3600 = one turn
            lv_image_set_rotation(timerObj(t), (millis() / 2) % 3600);
        });
        if (i == 2) lv_image_set_scale(image, 190);
    }
}

inline void pageQrCode(lv_obj_t *body) {
    const char *link = "https://lonelybinary.com";
    lv_obj_t *qr = lv_qrcode_create(body);
    lv_qrcode_set_size(qr, 50);
    lv_qrcode_set_dark_color(qr, lv_color_black());
    lv_qrcode_set_light_color(qr, lv_color_white());
    lv_qrcode_update(qr, link, strlen(link));
    lv_obj_set_style_border_color(qr, lv_color_white(), 0);
    lv_obj_set_style_border_width(qr, 3, 0);
    lv_obj_align(qr, LV_ALIGN_LEFT_MID, 12, 0);
    text(body, "lonelybinary.com", &lv_font_montserrat_18, 84, 0);
}

// ---- things you can use: press to try --------------------------------------

inline void pageButton(lv_obj_t *body) {
    lv_obj_t *button = lv_button_create(body);
    lv_obj_align(button, LV_ALIGN_LEFT_MID, 24, 0);
    lv_label_set_text(lv_label_create(button), "Press me");
    lv_obj_t *count = valueLabel(body, "0 times");
    lv_obj_add_event_cb(button, [](lv_event_t *e) {
        lv_obj_t *count = (lv_obj_t *)lv_event_get_user_data(e);
        lv_label_set_text_fmt(count, "%d times", atoi(lv_label_get_text(count)) + 1);
    }, LV_EVENT_CLICKED, count);
}

inline void pageSwitch(lv_obj_t *body) {
    const char *names[2] = {"Wi-Fi", "Sound"};
    for (int i = 0; i < 2; i++) {
        text(body, names[i], &lv_font_montserrat_16, 16 + i * 136, 0);
        lv_obj_t *sw = lv_switch_create(body);
        lv_obj_set_size(sw, 48, 26);
        lv_obj_align(sw, LV_ALIGN_LEFT_MID, 74 + i * 136, 0);
        if (i == 0) lv_obj_add_state(sw, LV_STATE_CHECKED);
    }
}

inline void pageCheckbox(lv_obj_t *body) {
    const char *names[3] = {"Bread", "Milk", "Eggs"};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *box = lv_checkbox_create(body);
        lv_checkbox_set_text(box, names[i]);
        lv_obj_align(box, LV_ALIGN_LEFT_MID, 12 + i * 94, 0);
        if (i == 1) lv_obj_add_state(box, LV_STATE_CHECKED);
    }
}

inline void pageSlider(lv_obj_t *body) {
    // This one is real: it sets the light of the screen
    lv_obj_t *slider = lv_slider_create(body);
    lv_slider_set_range(slider, 5, 100);
    lv_slider_set_value(slider, 100, LV_ANIM_OFF);
    lv_obj_set_size(slider, 170, 10);
    lv_obj_align(slider, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_t *label = valueLabel(body, "100%");
    lv_obj_add_event_cb(slider, [](lv_event_t *e) {
        int v = lv_slider_get_value((lv_obj_t *)lv_event_get_target(e));
        display.backlight(v * 255 / 100);
        lv_label_set_text_fmt((lv_obj_t *)lv_event_get_user_data(e), "%d%%", v);
    }, LV_EVENT_VALUE_CHANGED, label);
    lv_obj_add_event_cb(slider, [](lv_event_t *) { display.backlight(255); }, LV_EVENT_DELETE, nullptr);
}

inline void pageArc(lv_obj_t *body) {
    lv_obj_t *arc = lv_arc_create(body);
    lv_obj_set_size(arc, 50, 50);
    lv_obj_set_style_arc_width(arc, 7, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 7, LV_PART_INDICATOR);
    lv_obj_set_style_pad_all(arc, 1, LV_PART_KNOB);
    lv_arc_set_value(arc, 40);
    lv_group_add_obj(lv_group_get_default(), arc);     // an arc does not join by itself
    lv_obj_align(arc, LV_ALIGN_LEFT_MID, 70, 2);
    lv_obj_t *label = text(body, "40", &lv_font_montserrat_32, 150, 0);
    lv_obj_add_event_cb(arc, [](lv_event_t *e) {
        lv_label_set_text_fmt((lv_obj_t *)lv_event_get_user_data(e), "%d",
                              (int)lv_arc_get_value((lv_obj_t *)lv_event_get_target(e)));
    }, LV_EVENT_VALUE_CHANGED, label);
}

inline void pageSpinbox(lv_obj_t *body) {
    // Wheel = change the digit, press = go to the next digit
    lv_obj_t *box = lv_spinbox_create(body);
    lv_spinbox_set_range(box, 0, 9999);
    lv_spinbox_set_digit_format(box, 4, 2);       // 4 digits, a point after 2
    lv_spinbox_set_value(box, 2450);
    lv_spinbox_set_step(box, 100);
    lv_obj_set_width(box, 110);
    lv_obj_set_style_pad_ver(box, 6, 0);
    lv_obj_set_style_text_font(box, &lv_font_montserrat_24, 0);
    lv_obj_center(box);
}

inline void pageRoller(lv_obj_t *body) {
    const char *choices[3] = {"Mon\nTue\nWed\nThu\nFri\nSat\nSun", "06\n07\n08\n09\n10\n11\n12", "00\n15\n30\n45"};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *roller = lv_roller_create(body);
        lv_roller_set_options(roller, choices[i], LV_ROLLER_MODE_INFINITE);
        lv_obj_set_style_text_font(roller, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_font(roller, &lv_font_montserrat_16, LV_PART_SELECTED);
        lv_obj_set_style_text_line_space(roller, 4, 0);
        lv_obj_set_size(roller, 76, 52);
        lv_obj_align(roller, LV_ALIGN_LEFT_MID, 16 + i * 88, 0);
    }
}

inline void pageDropdown(lv_obj_t *body) {
    lv_obj_t *drop = lv_dropdown_create(body);
    lv_dropdown_set_options(drop, "Weather\nMusic\nClock\nGames");
    lv_dropdown_set_dir(drop, LV_DIR_RIGHT);
    lv_dropdown_set_symbol(drop, LV_SYMBOL_RIGHT);
    lv_obj_set_width(drop, 106);
    lv_obj_align(drop, LV_ALIGN_LEFT_MID, 8, 0);
    lv_obj_t *list = lv_dropdown_get_list(drop);
    lv_obj_set_style_min_width(list, 70, 0);
    lv_obj_set_style_max_height(list, 70, 0);
    lv_obj_set_style_text_font(list, &lv_font_montserrat_12, 0);
    lv_obj_set_style_pad_all(list, 4, 0);
}

inline void pageButtonMatrix(lv_obj_t *body) {
    static const char *const keys[] = {LV_SYMBOL_PREV, LV_SYMBOL_PLAY, LV_SYMBOL_NEXT, LV_SYMBOL_VOLUME_MAX, ""};
    lv_obj_t *matrix = lv_buttonmatrix_create(body);
    lv_buttonmatrix_set_map(matrix, keys);
    lv_obj_set_size(matrix, 272, 50);
    lv_obj_set_style_pad_all(matrix, 5, 0);
    lv_obj_set_style_pad_column(matrix, 6, 0);
    lv_obj_center(matrix);
}

inline void pageKeyboard(lv_obj_t *body) {
    lv_obj_t *field = lv_textarea_create(body);
    lv_textarea_set_one_line(field, true);
    lv_textarea_set_placeholder_text(field, "PIN");
    lv_obj_set_width(field, 84);
    lv_obj_set_style_pad_ver(field, 6, 0);
    lv_obj_align(field, LV_ALIGN_LEFT_MID, 4, 0);
    lv_group_remove_obj(field);                  // the keyboard types into it

    static const char *const keys[] = {"1", "2", "3", "4", "5", "\n",
                                       "6", "7", "8", "9", "0", LV_SYMBOL_BACKSPACE, ""};
    static const lv_buttonmatrix_ctrl_t widths[11] = {
        LV_BUTTONMATRIX_CTRL_WIDTH_1, LV_BUTTONMATRIX_CTRL_WIDTH_1, LV_BUTTONMATRIX_CTRL_WIDTH_1,
        LV_BUTTONMATRIX_CTRL_WIDTH_1, LV_BUTTONMATRIX_CTRL_WIDTH_1, LV_BUTTONMATRIX_CTRL_WIDTH_1,
        LV_BUTTONMATRIX_CTRL_WIDTH_1, LV_BUTTONMATRIX_CTRL_WIDTH_1, LV_BUTTONMATRIX_CTRL_WIDTH_1,
        LV_BUTTONMATRIX_CTRL_WIDTH_1, LV_BUTTONMATRIX_CTRL_WIDTH_1};
    lv_obj_t *keyboard = lv_keyboard_create(body);
    lv_keyboard_set_map(keyboard, LV_KEYBOARD_MODE_USER_1, keys, widths);
    lv_keyboard_set_mode(keyboard, LV_KEYBOARD_MODE_USER_1);
    lv_obj_set_size(keyboard, 188, 54);
    lv_obj_set_style_pad_all(keyboard, 2, 0);
    lv_obj_set_style_pad_gap(keyboard, 3, 0);
    lv_obj_align(keyboard, LV_ALIGN_RIGHT_MID, -2, 0);
    lv_keyboard_set_textarea(keyboard, field);
}

inline void pageList(lv_obj_t *body) {
    lv_obj_t *list = lv_list_create(body);
    lv_obj_set_size(list, 272, 54);
    lv_obj_center(list);
    lv_obj_set_style_pad_ver(list, 0, 0);
    const char *icons[] = {LV_SYMBOL_WIFI, LV_SYMBOL_AUDIO, LV_SYMBOL_BATTERY_3, LV_SYMBOL_SETTINGS};
    const char *names[] = {"Network", "Music", "Battery", "Settings"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *row = lv_list_add_button(list, icons[i], names[i]);
        lv_obj_set_style_pad_ver(row, 5, 0);
    }
}

inline void pageTabview(lv_obj_t *body) {
    lv_obj_t *tabs = lv_tabview_create(body);
    lv_tabview_set_tab_bar_size(tabs, 24);
    const char *names[] = {"Today", "Week", "Month"};
    const char *texts[] = {"24\xC2\xB0  sunny", "21\xC2\xB0  some rain", "23\xC2\xB0  on average"};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *tab = lv_tabview_add_tab(tabs, names[i]);
        lv_obj_set_style_pad_all(tab, 4, 0);
        lv_obj_remove_flag(tab, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *label = text(tab, texts[i], &lv_font_montserrat_18, 0, 0);
        lv_obj_center(label);
    }
    lv_group_remove_obj(lv_tabview_get_content(tabs));
}

inline void pageMsgbox(lv_obj_t *body) {
    static lv_obj_t *button;
    button = lv_button_create(body);
    lv_label_set_text(lv_label_create(button), "Delete the file");
    lv_obj_center(button);
    lv_obj_add_event_cb(button, [](lv_event_t *) {
        lv_group_remove_obj(button);             // out of reach while the box is open
        lv_obj_t *box = lv_msgbox_create(lv_obj_get_parent(button));
        lv_obj_set_size(box, 276, 54);
        lv_obj_center(box);
        lv_msgbox_add_text(box, "Are you sure?");
        lv_obj_set_style_pad_all(lv_msgbox_get_content(box), 2, 0);
        for (const char *name : {"Yes", "No"}) {
            lv_obj_t *b = lv_msgbox_add_footer_button(box, name);
            lv_obj_set_height(b, 24);
            lv_obj_add_event_cb(b, [](lv_event_t *e) {
                lv_group_add_obj(lv_group_get_default(), button);
                lv_group_focus_obj(button);
                lv_msgbox_close_async((lv_obj_t *)lv_event_get_user_data(e));
            }, LV_EVENT_CLICKED, box);
            lv_group_focus_obj(b);               // the wheel goes to the answers
        }
        lv_obj_set_height(lv_msgbox_get_footer(box), 28);
        lv_obj_set_style_pad_all(lv_msgbox_get_footer(box), 2, 0);
    }, LV_EVENT_CLICKED, nullptr);
}

// ---- the table -------------------------------------------------------------

struct Page {
    const char *name;
    void      (*build)(lv_obj_t *body);
    bool        canTry;        // does the wheel work something on this page?
};

const Page pages[] = {
    {"Label",          pageLabel,         false},
    {"Scrolling text", pageScrollingText, false},
    {"Span",           pageSpan,          false},
    {"Button",         pageButton,        true},
    {"Switch",         pageSwitch,        true},
    {"Checkbox",       pageCheckbox,      true},
    {"Slider",         pageSlider,        true},
    {"Arc",            pageArc,           true},
    {"Spinbox",        pageSpinbox,       true},
    {"Roller",         pageRoller,        true},
    {"Dropdown",       pageDropdown,      true},
    {"Button matrix",  pageButtonMatrix,  true},
    {"Keyboard",       pageKeyboard,      true},
    {"List",           pageList,          true},
    {"Tab view",       pageTabview,       true},
    {"Message box",    pageMsgbox,        true},
    {"Bar",            pageBar,           false},
    {"LED",            pageLed,           false},
    {"Spinner",        pageSpinner,       false},
    {"Line chart",     pageLineChart,     false},
    {"Bar chart",      pageBarChart,      false},
    {"Scale",          pageScale,         false},
    {"Table",          pageTable,         false},
    {"Line",           pageLine,          false},
    {"Canvas",         pageCanvas,        false},
    {"Image",          pageImage,         false},
    {"QR code",        pageQrCode,        false},
};
const int PAGE_COUNT = sizeof(pages) / sizeof(pages[0]);
