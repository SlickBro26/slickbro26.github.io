#include "dash_ui.h"
#include "dash_lvgl_memory.h"
#include "dash_screen_cache.h"
#include "dash_health.h"
#include "ecu_data.h"
#include "esp_timer.h"
#include "remote_io.h"
#include "gauge_config.h"
#include "page_fonts.h"
#include "dash_layout.h"
#include "dash_preferences.h"
#include "settings_sync.h"
#include "ble_config.h"
#include "wifi_ota.h"
#include <stdint.h>
#include <stdatomic.h>

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "lvgl.h"
#include "bsp/display.h"
#include "bsp/esp32_s3_touch_amoled_1_75.h"

#define SCREEN_W 466
#define SCREEN_H 466

extern const lv_image_dsc_t dash_splash_image;
/* Provided by the build-time dark-start BSP patch. */
extern esp_err_t dash_bsp_display_reveal(void);
static lv_obj_t *screens[DASH_VIEW_COUNT];
static dash_layout_t layout;
static lv_obj_t *splash_screen;
static bool splash_visible = false;
static bool io_swipe_cancelled[REMOTE_IO_OUTPUT_COUNT];
static lv_point_t io_press_start[REMOTE_IO_OUTPUT_COUNT];
static lv_obj_t *rpm_arc, *boost_arc;
static lv_obj_t *rpm_value, *boost_value;
static lv_obj_t *bar_values[4], *bars[4], *bar_units[4];
/* Only the four positions on the active logical page have volatile state. */
static gauge_runtime_t runtime[DASH_GAUGES_PER_PAGE];
static uint8_t reading_colors[DASH_GAUGES_PER_PAGE];
typedef struct {lv_obj_t *arc,*value,*unit,*title;} arc_widgets_t;
static arc_widgets_t single, triple[3];
static engine_runtime_t engine_runtime;
static int applied_brightness=-1;
static uint8_t last_placement[DASH_VIEW_COUNT][DASH_GAUGES_PER_PAGE];
static uint8_t last_fill[DASH_VIEW_COUNT][DASH_GAUGES_PER_PAGE];
static bool touch_down, touch_moved, tap_pending;
static uint32_t press_ms, tap_ms;
static lv_point_t press_point;
static lv_obj_t *status_label[DASH_VIEW_COUNT];
static int status_cache[DASH_VIEW_COUNT];
static int pending_page=-1; /* protected by BSP LVGL lock, not a callback-side load */
static bool ui_ready;
static uint32_t last_sample_ms,last_health_ms;
static lv_obj_t *io_buttons[REMOTE_IO_OUTPUT_COUNT];
static lv_obj_t *io_button_labels[REMOTE_IO_OUTPUT_COUNT];
static lv_obj_t *slot_dropdown, *channel_dropdown;
static lv_obj_t *section_buttons[3], *section_panels[3];
static lv_obj_t *color_buttons[5], *color_text[5];
static lv_obj_t *low_toggle, *high_toggle, *threshold_values[4];
static lv_obj_t *range_values[2], *unit_button;
static int edit_slot = 0, edit_section = 0;
static unsigned config_slot_count;
static uint8_t config_slot_ids[GAUGE_SLOTS];
static bool config_refreshing = false;
static lv_obj_t *slot_titles[2], *slot_units[2], *bar_titles[4];
static int active_screen;
static dash_view_t active_view(void){return dash_layout_view(&layout,(unsigned)active_screen);}
static bool gauge_view(unsigned view){return view!=DASH_VIEW_IO&&view!=DASH_VIEW_CONFIG;}
static void render_active_gauges(void);
static bool ensure_screen(dash_view_t view);
static unsigned cached_mask(void);
static void sample_active_gauges(const ecu_data_t *d,uint32_t now);
static void refresh_active_status(bool connected);
static void refresh_active_io(void);
static atomic_bool ota_requested,ota_active;
static lv_obj_t *pairing_overlay,*pairing_label;
static uint32_t shown_code;
static bool output_state_cache[REMOTE_IO_OUTPUT_COUNT];
static int bar_pct_cache[4] = {-1, -1, -1, -1};
static int arc_pct_cache[DASH_VIEW_COUNT][DASH_GAUGES_PER_PAGE];
static uint32_t color_cache[DASH_VIEW_COUNT][DASH_GAUGES_PER_PAGE];

static lv_color_t C_BG, C_PANEL, C_TEXT, C_MUTED, C_CYAN, C_ORANGE, C_GREEN;

/* Register text bounds at creation; refit only when a preset, placement or
 * actual label text changes. Larger RC4 presets use the available text area. */
typedef struct {
    lv_obj_t *label;
    uint8_t page, base;
    uint16_t max_w, max_h;
} font_label_t;
static font_label_t font_labels[160];
static unsigned font_label_count;
static uint8_t building_page;
static uint8_t applied_fonts[DASH_VIEW_COUNT];
static lv_obj_t *font_overlay;
static lv_obj_t *font_level_text[DASH_PAGE_COUNT];
static const char *const font_level_names[]={"SMALL","DEFAULT","LARGE","X-LARGE"};

typedef struct { unsigned px; const lv_font_t *font; } font_choice_t;
LV_FONT_DECLARE(dash_font_montserrat_56)
LV_FONT_DECLARE(dash_font_montserrat_64)
static const font_choice_t font_choices[] = {
    {64,&dash_font_montserrat_64},
    {56,&dash_font_montserrat_56},
#if LV_FONT_MONTSERRAT_48
    {48,&lv_font_montserrat_48},
#endif
#if LV_FONT_MONTSERRAT_40
    {40,&lv_font_montserrat_40},
#endif
#if LV_FONT_MONTSERRAT_36
    {36,&lv_font_montserrat_36},
#endif
#if LV_FONT_MONTSERRAT_34
    {34,&lv_font_montserrat_34},
#endif
#if LV_FONT_MONTSERRAT_32
    {32,&lv_font_montserrat_32},
#endif
#if LV_FONT_MONTSERRAT_30
    {30,&lv_font_montserrat_30},
#endif
    {28,&lv_font_montserrat_28},
#if LV_FONT_MONTSERRAT_26
    {26,&lv_font_montserrat_26},
#endif
#if LV_FONT_MONTSERRAT_24
    {24,&lv_font_montserrat_24},
#endif
#if LV_FONT_MONTSERRAT_22
    {22,&lv_font_montserrat_22},
#endif
    {20,&lv_font_montserrat_20},
#if LV_FONT_MONTSERRAT_18
    {18,&lv_font_montserrat_18},
#endif
    {16,&lv_font_montserrat_16},
    {14,&lv_font_montserrat_14},
#if LV_FONT_MONTSERRAT_12
    {12,&lv_font_montserrat_12},
#endif
};

static unsigned original_role(int size) {
    /* V15's requested 24px bar value actually used Montserrat 20. */
    return size>=36?36:size>=28?28:size>=20?20:size>=16?16:14;
}
static const lv_font_t *font_at_or_below(unsigned px) {
    for(unsigned i=0;i<sizeof(font_choices)/sizeof(font_choices[0]);i++)
        if(font_choices[i].px<=px) return font_choices[i].font;
    return font_choices[sizeof(font_choices)/sizeof(font_choices[0])-1].font;
}
static const lv_font_t *font_fit(lv_obj_t *obj,const char *text,unsigned target,int w,int h) {
    int32_t letter=lv_obj_get_style_text_letter_space(obj,LV_PART_MAIN);
    int32_t line=lv_obj_get_style_text_line_space(obj,LV_PART_MAIN);
    for(unsigned i=0;i<sizeof(font_choices)/sizeof(font_choices[0]);i++) {
        const font_choice_t *candidate=&font_choices[i];
        if(candidate->px>target) continue;
        lv_point_t extent;
        lv_text_get_size(&extent,text,candidate->font,letter,line,32767,LV_TEXT_FLAG_EXPAND);
        if(extent.x<=w && extent.y<=h) return candidate->font;
    }
    return font_choices[sizeof(font_choices)/sizeof(font_choices[0])-1].font;
}
static void apply_label_font(const font_label_t *entry) {
    uint8_t level=applied_fonts[entry->page];
    const lv_font_t *font=font_fit(entry->label,lv_label_get_text(entry->label),
                  page_font_target_size(entry->base,level),entry->max_w,entry->max_h);
    if(lv_obj_get_style_text_font(entry->label,LV_PART_MAIN)!=font)
        lv_obj_set_style_text_font(entry->label,font,LV_PART_MAIN);
}
static void register_font_label(lv_obj_t *label,int size,int w,int h) {
    if(font_label_count>=sizeof(font_labels)/sizeof(font_labels[0])) return;
    font_label_t *entry=&font_labels[font_label_count++];
    *entry=(font_label_t){label,building_page,(uint8_t)original_role(size),(uint16_t)w,(uint16_t)h};
    lv_obj_set_style_text_font(label,font_at_or_below(entry->base),LV_PART_MAIN);
}
static void set_fitted_text(lv_obj_t *label,const char *text) {
    if(strcmp(lv_label_get_text(label),text)==0) return;
    lv_label_set_text(label,text);
    for(unsigned i=0;i<font_label_count;i++) {
        if(font_labels[i].label==label) {apply_label_font(&font_labels[i]);break;}
    }
}
/* The two configuration dropdowns have their own text style and popup list. */
static void apply_dropdown_font(lv_obj_t *dd) {
    if(!dd) return;
    uint8_t level=applied_fonts[3];
    lv_obj_t *list=lv_dropdown_get_list(dd);
    if(level>=PAGE_FONT_LEVEL_COUNT) {
        lv_obj_remove_local_style_prop(dd,LV_STYLE_TEXT_FONT,LV_PART_MAIN);
        if(list) {
            lv_obj_remove_local_style_prop(list,LV_STYLE_TEXT_FONT,LV_PART_MAIN);
            lv_obj_remove_local_style_prop(list,LV_STYLE_TEXT_FONT,LV_PART_SELECTED);
        }
        return;
    }
    unsigned size=page_font_target_size(14,level);
    char text[64];
    lv_dropdown_get_selected_str(dd,text,sizeof(text));
    const lv_font_t *f=font_fit(dd,text,size,193,28);
    lv_obj_set_style_text_font(dd,f,LV_PART_MAIN);
    if(list && lv_dropdown_is_open(dd)) {
        /* All choices share one popup font, independent of the selected row. */
        const char *options=lv_dropdown_get_options(dd);
        const lv_font_t *list_font=font_at_or_below(size);
        /* Fit all popup rows to the original width, not only the selected row.
         * Width is measured separately from the dropdown's one-line height. */
        for(unsigned i=0;i<sizeof(font_choices)/sizeof(font_choices[0]);i++){
            const font_choice_t *candidate=&font_choices[i];
            if(candidate->px>size)continue;
            lv_point_t extent;
            lv_text_get_size(&extent,options,candidate->font,
                lv_obj_get_style_text_letter_space(list,LV_PART_MAIN),0,32767,LV_TEXT_FLAG_EXPAND);
            if(extent.x<=211){list_font=candidate->font;break;}
        }
        lv_obj_set_style_text_font(list,list_font,LV_PART_MAIN);
        lv_obj_set_style_text_font(list,list_font,LV_PART_SELECTED);
    }
}
static void dropdown_opened(lv_event_t *e) {
    apply_dropdown_font(lv_event_get_target(e));
}
static void apply_page_fonts(void) {
    uint8_t legacy[DASH_PAGE_COUNT];page_fonts_get(legacy);
    uint8_t gauge_level=PAGE_FONT_DEFAULT;
    unsigned page=(unsigned)active_screen;
    if(page<layout.count)gauge_level=page<2?legacy[page]:layout.extra_fonts[page-2];
    dash_view_t view=active_view();
    uint8_t next=gauge_view(view)?gauge_level:legacy[view];
    if(applied_fonts[view]!=next){
        applied_fonts[view]=next;
        for(unsigned i=0;i<font_label_count;i++)
            if(font_labels[i].page==view)apply_label_font(&font_labels[i]);
        if(view==DASH_VIEW_CONFIG){apply_dropdown_font(slot_dropdown);apply_dropdown_font(channel_dropdown);}
    }
    if(view==DASH_VIEW_CONFIG)for(unsigned i=0;i<DASH_PAGE_COUNT;i++)
        if(font_level_text[i])set_fitted_text(font_level_text[i],font_level_names[legacy[i]]);
}
static lv_obj_t *make_label(lv_obj_t *parent, const char *text, int x, int y,
                            int w, int h, int size, lv_color_t color)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_size(label, w, h);
    register_font_label(label,size,w,h);
    if(gauge_view(building_page))lv_label_set_long_mode(label,LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_color(label, color, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    return label;
}

static void style_screen(lv_obj_t *screen)
{
    lv_obj_remove_style_all(screen);
    lv_obj_set_size(screen, SCREEN_W, SCREEN_H);
    lv_obj_set_style_bg_color(screen, C_BG, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_scrollbar_mode(screen, LV_SCROLLBAR_MODE_OFF);
}

static void make_header(lv_obj_t *screen, const char *title)
{
    make_label(screen, title, 42, 22, 382, 26, 20, C_TEXT);
    lv_obj_t *line = lv_obj_create(screen);
    lv_obj_remove_style_all(line);
    lv_obj_set_pos(line, 75, 53);
    lv_obj_set_size(line, 316, 2);
    lv_obj_set_style_bg_color(line, C_PANEL, 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
}

static void make_footer(lv_obj_t *screen, int page)
{
    /* Screen 1 keeps the footer just inside the lower perimeter arc. */
    int y = page == DASH_VIEW_THREE ? 405 : (page == DASH_VIEW_TWO || page == DASH_VIEW_ONE) ? 412 : 426;
    status_label[page] = make_label(screen, "NO CAN", 172, y, 122, 18, 14, C_ORANGE);
}

static lv_obj_t *make_arc(lv_obj_t *parent, int x, int y, int size,
                          int start, int end, lv_color_t color)
{
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_set_size(arc, size, size);
    lv_obj_set_pos(arc, x, y);
    lv_arc_set_rotation(arc, 0);
    lv_arc_set_bg_angles(arc, start, end);
    lv_arc_set_angles(arc, start, end);
    lv_arc_set_range(arc, 0, 100);
    lv_arc_set_value(arc, 0);
    lv_obj_remove_style(arc, NULL, LV_PART_KNOB);
    lv_obj_set_style_arc_width(arc, 10, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, lv_color_hex(0x26313D), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 10, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, color, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_MAIN);
    /* Square indicator ends prevent a distracting colored sliver at the arc endpoint. */
    lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_border_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_clickable(arc, false);
    return arc;
}

static int gauge_percent(const gauge_config_t *c, float value)
{
    if (!isfinite(value) || c->max_value<=c->min_value) return 0;
    float pct=(value-c->min_value)/(c->max_value-c->min_value)*100.0f;
    if(pct<0) pct=0;
    if(pct>100) pct=100;
    return (int)pct;
}

static void build_screen1(void)
{
    lv_obj_t *s = screens[0];

    /* Mirrored half-moon gauges: RPM above the centerline, boost below. */
    rpm_arc = make_arc(s, 23, 23, 420, 205, 335, C_CYAN);
    rpm_value = make_label(s, "--", 102, 96, 262, 56, 28, C_TEXT);
    slot_units[0] = make_label(s, "RPM", 148, 154, 170, 26, 14, C_MUTED);
    slot_titles[0] = make_label(s, "RPM", 98, 184, 270, 30, 16, C_CYAN);

    lv_obj_t *center_line = lv_obj_create(s);
    lv_obj_remove_style_all(center_line);
    lv_obj_set_pos(center_line, 92, 228);
    lv_obj_set_size(center_line, 282, 2);
    lv_obj_set_style_bg_color(center_line, C_PANEL, 0);
    lv_obj_set_style_bg_opa(center_line, LV_OPA_COVER, 0);

    slot_titles[1] = make_label(s, "BOOST", 98, 244, 270, 30, 16, C_ORANGE);
    /* Unit label is updated when channel assignment changes. */
    slot_units[1] = make_label(s, "PSI", 148, 278, 170, 26, 14, C_MUTED);
    boost_value = make_label(s, "--", 102, 306, 262, 56, 28, C_TEXT);
    boost_arc = make_arc(s, 23, 23, 420, 25, 155, C_ORANGE);
    lv_arc_set_mode(boost_arc, LV_ARC_MODE_REVERSE);
    lv_arc_set_value(boost_arc, 0);

    make_footer(s, 0);
}

static void build_screen2(void)
{
    lv_obj_t *s = screens[1];
    make_header(s, "ENGINE VITALS");
    const char *names[4] = {"COOLANT", "OIL PRESS", "AFR", "INTAKE AIR"};
    lv_color_t colors[4] = {C_GREEN, C_CYAN, C_ORANGE, C_CYAN};
    for (int i = 0; i < 4; ++i) {
        int y = 72 + i * 84;
        bar_titles[i] = make_label(s, names[i], 78, y - 2, 154, 32, 14, C_MUTED);
        bar_values[i] = make_label(s, "--", 234, y - 17, 148, 62, 24, C_TEXT);
        lv_obj_set_style_text_align(bar_values[i], LV_TEXT_ALIGN_RIGHT, 0);
        bar_units[i]=make_label(s,"",234,y+21,148,24,14,C_MUTED);
        lv_obj_set_style_text_align(bar_units[i],LV_TEXT_ALIGN_RIGHT,0);
        lv_obj_set_hidden(bar_units[i],true);
        bars[i] = lv_bar_create(s);
        /* Keep the existing row pitch and bar length; reserve room above for
         * the larger reading and optional second-line unit. */
        lv_obj_set_pos(bars[i], 78, y + 46);
        lv_obj_set_size(bars[i], 310, 13);
        lv_bar_set_range(bars[i], 0, 100);
        lv_bar_set_mode(bars[i], LV_BAR_MODE_RANGE);
        lv_bar_set_value(bars[i], 0, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(bars[i], lv_color_hex(0x26313D), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(bars[i], LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_radius(bars[i], 7, LV_PART_MAIN);
        lv_obj_set_style_bg_color(bars[i], colors[i], LV_PART_INDICATOR);
        lv_obj_set_style_bg_opa(bars[i], LV_OPA_COVER, LV_PART_INDICATOR);
        lv_obj_set_style_radius(bars[i], 7, LV_PART_INDICATOR);
    }
    make_footer(s, 1);
}

/* New templates: full perimeter sweep and the three-gauge cluster.
 * LVGL angles start at the right; increasing angles travel clockwise.
 * Rotation 145 + a 250 degree sweep starts lower-left, ends lower-right. */
static lv_obj_t *make_sweep(lv_obj_t *s,int x,int y,int size,int width,lv_color_t color) {
    lv_obj_t *arc=make_arc(s,x,y,size,0,250,color);
    lv_arc_set_rotation(arc,145);
    lv_arc_set_value(arc,0);
    lv_obj_set_style_arc_width(arc,width,LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc,width,LV_PART_INDICATOR);
    return arc;
}
static void build_single(void) {
    lv_obj_t *s=screens[DASH_VIEW_ONE];
    single.arc=make_sweep(s,23,23,420,14,C_CYAN);
    single.title=make_label(s,"",86,130,294,38,20,C_CYAN);
    single.value=make_label(s,"--",50,174,366,82,36,C_TEXT);
    single.unit=make_label(s,"",113,260,240,38,20,C_MUTED);
    make_footer(s,DASH_VIEW_ONE);
}
static void build_triple(void) {
    lv_obj_t *s=screens[DASH_VIEW_THREE];
    /* One 420px circle: upper half, lower-left quarter, lower-right quarter.
     * Equal 20-degree gaps centered at LVGL 0, 90, and 180 degrees.
     * LVGL 0 is right; its angles increase clockwise. */
    triple[0].arc=make_arc(s,23,23,420,190,350,C_CYAN);
    triple[1].arc=make_arc(s,23,23,420,100,170,C_CYAN);
    triple[2].arc=make_arc(s,23,23,420,10,80,C_CYAN);
    triple[0].value=make_label(s,"--",108,84,250,56,28,C_TEXT);
    triple[0].unit=make_label(s,"",148,142,170,26,14,C_MUTED);
    triple[0].title=make_label(s,"",98,170,270,30,16,C_CYAN);
    for(unsigned i=1;i<3;i++){
        /* Reverse the two bottom sweeps so all three fill left to right. */
        lv_arc_set_mode(triple[i].arc,LV_ARC_MODE_REVERSE);
        lv_arc_set_value(triple[i].arc,0);
        int x=i==1?62:252;
        triple[i].title=make_label(s,"",x,248,152,28,14,C_CYAN);
        triple[i].value=make_label(s,"--",x,278,152,56,28,C_TEXT);
        triple[i].unit=make_label(s,"",x+22,336,108,26,14,C_MUTED);
    }
    make_footer(s,DASH_VIEW_THREE);
}

/* Treat a moving touch as navigation, never as an output command. */
static void io_button_event(lv_event_t *e)
{
    int index = (int)(intptr_t)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        io_swipe_cancelled[index] = false;
        lv_indev_t *indev = lv_indev_get_act();
        if (indev) lv_indev_get_point(indev, &io_press_start[index]);
    } else if (code == LV_EVENT_PRESSING || code == LV_EVENT_RELEASED) {
        lv_indev_t *indev = lv_indev_get_act();
        if (indev) {
            lv_point_t pt;
            lv_indev_get_point(indev, &pt);
            if (LV_ABS(pt.x - io_press_start[index].x) > 18 ||
                LV_ABS(pt.y - io_press_start[index].y) > 18)
                io_swipe_cancelled[index] = true;
        }
    } else if (code == LV_EVENT_GESTURE) {
        io_swipe_cancelled[index] = true;
    } else if (code == LV_EVENT_CLICKED && !io_swipe_cancelled[index] && pending_page<0 && !atomic_load(&ota_active)) {
        remote_io_toggle_output((uint8_t)index);
    }
}

static void build_screen3(void)
{
    lv_obj_t *s = screens[2];
    make_header(s, "REMOTE I/O");
    const char *names[4] = {"AUX 1", "AUX 2", "AUX 3", "AUX 4"};
    for (int i = 0; i < 4; ++i) {
        int x = (i % 2) ? 244 : 62;
        int y = (i / 2) ? 258 : 104;
        io_buttons[i] = lv_btn_create(s);
        lv_obj_set_pos(io_buttons[i], x, y);
        lv_obj_set_size(io_buttons[i], 160, 112);
        lv_obj_set_style_radius(io_buttons[i], 16, 0);
        lv_obj_set_style_bg_color(io_buttons[i], lv_color_hex(0x202B36), 0);
        lv_obj_set_style_bg_opa(io_buttons[i], LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(io_buttons[i], 2, 0);
        lv_obj_set_style_border_color(io_buttons[i], lv_color_hex(0x455362), 0);
        lv_obj_add_event_cb(io_buttons[i], io_button_event, LV_EVENT_PRESSED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(io_buttons[i], io_button_event, LV_EVENT_PRESSING, (void *)(intptr_t)i);
        lv_obj_add_event_cb(io_buttons[i], io_button_event, LV_EVENT_RELEASED, (void *)(intptr_t)i);
        lv_obj_add_event_cb(io_buttons[i], io_button_event, LV_EVENT_GESTURE, (void *)(intptr_t)i);
        lv_obj_add_event_cb(io_buttons[i], io_button_event, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        io_button_labels[i] = lv_label_create(io_buttons[i]);
        lv_label_set_text_fmt(io_button_labels[i], "%s\nOFF", names[i]);
        lv_obj_center(io_button_labels[i]);
        register_font_label(io_button_labels[i],16,148,98);
        lv_obj_set_style_text_align(io_button_labels[i], LV_TEXT_ALIGN_CENTER, 0);
    }
    make_label(s, "SIMULATED OUTPUTS", 90, 386, 286, 18, 14, C_MUTED);
    make_footer(s, 2);
}

static lv_obj_t *config_button(lv_obj_t *parent,const char *label,int x,int y,int w,int h,
                                lv_event_cb_t cb,intptr_t userdata)
{
    lv_obj_t *button=lv_btn_create(parent);
    lv_obj_set_pos(button,x,y);lv_obj_set_size(button,w,h);
    lv_obj_set_style_radius(button,8,0);
    lv_obj_set_style_bg_color(button,lv_color_hex(0x26313D),0);
    lv_obj_add_event_cb(button,cb,LV_EVENT_CLICKED,(void *)userdata);
    lv_obj_t *text=lv_label_create(button);
    lv_label_set_text(text,label);
    register_font_label(text,14,w-12,h-6);
    lv_obj_center(text);
    return button;
}

static uint8_t *color_field(gauge_config_t *c, int index)
{
    switch (index) {
        case 0: return &c->normal_color;
        case 1: return &c->warn_low_color;
        case 2: return &c->danger_low_color;
        case 3: return &c->warn_high_color;
        default: return &c->danger_high_color;
    }
}

static void show_number(lv_obj_t *label, float value, float step)
{
    char number[32];
    if (step >= 1.0f) snprintf(number, sizeof(number), "%.0f", (double)value);
    else snprintf(number, sizeof(number), "%.1f", (double)value);
    set_fitted_text(label, number);
}

static unsigned config_index(void){
    for(unsigned i=0;i<config_slot_count;i++)if(config_slot_ids[i]==edit_slot)return i;
    return 0;
}
static void refresh_slot_options(void){
    char options[384];size_t used=0;config_slot_count=0;options[0]=0;
    for(unsigned p=0;p<layout.count;p++)for(unsigned g=0;g<layout.gauges[p];g++){
        const char *sep=used?"\n":"";
        int n=snprintf(options+used,sizeof(options)-used,"%sPAGE %u / G%u",sep,p+1,g+1);
        if(n<0||(size_t)n>=sizeof(options)-used)break;
        used+=(size_t)n;config_slot_ids[config_slot_count++]=(uint8_t)dash_layout_slot(p,g);
    }
    config_refreshing=true;
    lv_dropdown_set_options(slot_dropdown,options);
    unsigned index=config_index();edit_slot=config_slot_ids[index];
    lv_dropdown_set_selected(slot_dropdown,index);
    config_refreshing=false;
}
static void refresh_config_editor(void)
{
    if(!slot_dropdown || !channel_dropdown || !unit_button)return;
    gauge_config_t copy; dash_config_get_slot(edit_slot,&copy);
    gauge_config_t *c=&copy;
    config_refreshing = true;
    lv_dropdown_set_selected(slot_dropdown, config_index());
    lv_dropdown_set_selected(channel_dropdown, c->channel);
    set_fitted_text(lv_obj_get_child(unit_button,0), gauge_unit(c));
    apply_dropdown_font(slot_dropdown);
    apply_dropdown_font(channel_dropdown);
    if (gauge_has_alternate(c->channel)) lv_obj_remove_state(unit_button, LV_STATE_DISABLED);
    else lv_obj_add_state(unit_button, LV_STATE_DISABLED);
    for (int i = 0; i < 3; ++i) {
        lv_obj_set_hidden(section_panels[i], i != edit_section);
        lv_obj_set_style_bg_color(section_buttons[i], i == edit_section ? C_CYAN : C_PANEL, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(section_buttons[i], 0),
                                    i == edit_section ? C_BG : C_TEXT, 0);
    }
    for (int i = 0; i < 5; ++i) {
        uint8_t idx = *color_field(c, i);
        uint32_t rgb=dash_palette_rgb(idx);
        lv_obj_set_style_bg_color(color_buttons[i], lv_color_hex(rgb), 0);
        unsigned luminance=299*((rgb>>16)&255)+587*((rgb>>8)&255)+114*(rgb&255);
        lv_obj_set_style_text_color(color_text[i], luminance>140000 ? C_BG : C_TEXT, 0);
    }
    lv_obj_set_style_bg_color(low_toggle, c->low_enabled ? C_GREEN : C_PANEL, 0);
    lv_obj_set_style_bg_color(high_toggle, c->high_enabled ? C_GREEN : C_PANEL, 0);
    set_fitted_text(lv_obj_get_child(low_toggle, 0), c->low_enabled ? "LOW ON" : "LOW OFF");
    set_fitted_text(lv_obj_get_child(high_toggle, 0), c->high_enabled ? "HIGH ON" : "HIGH OFF");
    const float alarm_values[4] = {c->warn_low, c->danger_low, c->warn_high, c->danger_high};
    for (int i = 0; i < 4; ++i)
        show_number(threshold_values[i], alarm_values[i], gauge_step(c));
    show_number(range_values[0], c->min_value, gauge_step(c));
    show_number(range_values[1], c->max_value, gauge_step(c));
    config_refreshing = false;
}

static void slot_changed(lv_event_t *e)
{
    if(atomic_load(&ota_active))return;
    if (config_refreshing) return;
    unsigned index=lv_dropdown_get_selected(lv_event_get_target(e));
    if(index>=config_slot_count)return;
    edit_slot=config_slot_ids[index];
    refresh_config_editor();
}

static void channel_changed(lv_event_t *e)
{
    if(atomic_load(&ota_active))return;
    if (config_refreshing) return;
    gauge_config_t copy; dash_config_get_slot(edit_slot,&copy);
    gauge_config_t *c=&copy;
    uint8_t channel = (uint8_t)lv_dropdown_get_selected(lv_event_get_target(e));
    if (channel >= GAUGE_CHANNEL_COUNT || c->channel == channel) return;
    c->channel = channel;
    c->alternate_unit = 0;
    const gauge_channel_t *g = &gauge_channels[channel];
    c->min_value = g->min_value;
    c->max_value = g->max_value;
    c->warn_low = g->min_value + (g->max_value - g->min_value) * 0.15f;
    c->danger_low = g->min_value + (g->max_value - g->min_value) * 0.05f;
    c->warn_high = g->min_value + (g->max_value - g->min_value) * 0.8f;
    c->danger_high = g->min_value + (g->max_value - g->min_value) * 0.95f;
    dash_config_edit_slot(edit_slot,c);settings_changed();
    refresh_config_editor();
}

static void color_changed(lv_event_t *e)
{
    if(atomic_load(&ota_active))return;
    int index = (int)(intptr_t)lv_event_get_user_data(e);
    gauge_config_t copy; dash_config_get_slot(edit_slot,&copy);
    gauge_config_t *c=&copy;
    uint8_t *color = color_field(c, index);
    *color = (uint8_t)((*color + 1) % dash_palette_count());
    dash_config_edit_slot(edit_slot,c);settings_changed();
    refresh_config_editor();
}

static void toggle_changed(lv_event_t *e)
{
    if(atomic_load(&ota_active))return;
    int index = (int)(intptr_t)lv_event_get_user_data(e);
    gauge_config_t copy; dash_config_get_slot(edit_slot,&copy);
    gauge_config_t *c=&copy;
    if (index == 0) c->low_enabled = !c->low_enabled;
    else c->high_enabled = !c->high_enabled;
    dash_config_edit_slot(edit_slot,c);settings_changed();
    refresh_config_editor();
}

static void section_changed(lv_event_t *e)
{
    if(atomic_load(&ota_active))return;
    edit_section = (int)(intptr_t)lv_event_get_user_data(e);
    refresh_config_editor();
}

static void threshold_changed(lv_event_t *e)
{
    if(atomic_load(&ota_active))return;
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    int index = code / 2;
    int direction = (code % 2) ? 1 : -1;
    gauge_config_t copy; dash_config_get_slot(edit_slot,&copy);
    gauge_config_t *c=&copy;
    float *fields[4] = {&c->warn_low, &c->danger_low, &c->warn_high, &c->danger_high};
    float step = gauge_step(c);
    float next = *fields[index] + step * direction;
    /* Preserve low danger <= low warning and high warning <= high danger. */
    if (index == 0 && next < c->danger_low) return;
    if (index == 1 && next > c->warn_low) return;
    if (index == 2 && next > c->danger_high) return;
    if (index == 3 && next < c->warn_high) return;
    *fields[index] = next;
    dash_config_edit_slot(edit_slot,c);settings_changed();
    refresh_config_editor();
}

static void range_changed(lv_event_t *e)
{
    if(atomic_load(&ota_active))return;
    int code = (int)(intptr_t)lv_event_get_user_data(e);
    int index = code / 2;
    int direction = (code % 2) ? 1 : -1;
    gauge_config_t copy; dash_config_get_slot(edit_slot,&copy);
    gauge_config_t *c=&copy;
    float step = gauge_step(c);
    float next = (index == 0 ? c->min_value : c->max_value) + step * direction;
    if (index == 0 && next >= c->max_value) return;
    if (index == 1 && next <= c->min_value) return;
    if (index == 0) c->min_value = next;
    else c->max_value = next;
    dash_config_edit_slot(edit_slot,c);settings_changed();
    refresh_config_editor();
}

static lv_obj_t *make_section_panel(lv_obj_t *parent)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_remove_style_all(panel);
    lv_obj_set_pos(panel, 30, 205);
    lv_obj_set_size(panel, 406, 213);
    lv_obj_set_scrollbar_mode(panel, LV_SCROLLBAR_MODE_OFF);
    return panel;
}

static void ota_button_event(lv_event_t *e)
{
    (void)e;
    if(!atomic_exchange(&ota_active,true))atomic_store(&ota_requested,true);
}

void dash_ui_ota_abort(void){atomic_store(&ota_active,false);}

bool dash_ui_take_ota_request(void)
{
    return atomic_exchange(&ota_requested,false);
}

/* Called by app_main, not from the LVGL event callback. Suspend the LVGL
   refresh timer before enabling Wi-Fi so SPI DMA allocations cease. */
esp_err_t dash_ui_suspend_for_ota(void)
{
    esp_err_t err=bsp_display_lock(1000);
    if(err!=ESP_OK)return err;
    lv_display_t *display=lv_display_get_default();
    lv_timer_t *refresh_timer=display?lv_display_get_refr_timer(display):NULL;
    if(!refresh_timer){bsp_display_unlock();return ESP_ERR_INVALID_STATE;}
    lv_obj_t *blank=lv_obj_create(NULL);
    if(!blank){bsp_display_unlock();return ESP_ERR_NO_MEM;}
    lv_obj_remove_style_all(blank);
    lv_obj_set_size(blank,SCREEN_W,SCREEN_H);
    lv_obj_set_style_bg_color(blank,lv_color_black(),0);
    lv_obj_set_style_bg_opa(blank,LV_OPA_COVER,0);
    if(pairing_overlay)lv_obj_set_hidden(pairing_overlay,true);
    shown_code=0;
    lv_scr_load(blank);
    /* Render while the refresh timer is still active. The BSP brightness
       SPI polling command drains queued color transfers before Wi-Fi starts. */
    lv_refr_now(display);
    err=bsp_display_brightness_set(0);
    if(err==ESP_OK){
        lv_timer_pause(refresh_timer);
    }else{
        lv_scr_load(screens[active_view()]);lv_obj_delete(blank);
        applied_brightness=-1; /* Restore normal brightness next update. */
    }
    bsp_display_unlock();
    return err;
}

static void unit_changed(lv_event_t *e)
{
    if(atomic_load(&ota_active))return;
    (void)e;
    gauge_config_t copy; dash_config_get_slot(edit_slot,&copy);
    gauge_config_t *c=&copy;
    gauge_set_unit(c, !c->alternate_unit);
    dash_config_edit_slot(edit_slot,c);settings_changed();
    refresh_config_editor();
}

static void font_dialog_open(lv_event_t *e) {
    if(atomic_load(&ota_active))return;
    (void)e;
    apply_page_fonts();
    lv_obj_set_hidden(font_overlay,false);
}
static void font_dialog_close(lv_event_t *e) {
    (void)e;
    lv_obj_set_hidden(font_overlay,true);
}
static void font_dialog_change(lv_event_t *e) {
    unsigned code=(unsigned)(intptr_t)lv_event_get_user_data(e);
    unsigned page=code/2;
    uint8_t current[DASH_PAGE_COUNT];
    page_fonts_get(current);
    if(page>=DASH_PAGE_COUNT) return;
    int next=(int)current[page]+((code&1)?1:-1);
    if(next<0 || next>=PAGE_FONT_LEVEL_COUNT) return;
    page_fonts_set(page,(uint8_t)next);settings_changed();
    apply_page_fonts();
}
static void font_dialog_reset(lv_event_t *e) {
    (void)e;
    page_fonts_reset();
    apply_page_fonts();
}
static void build_font_dialog(lv_obj_t *parent) {
    font_overlay=lv_obj_create(parent);
    style_screen(font_overlay);
    lv_obj_set_pos(font_overlay,0,0);
    make_header(font_overlay,"PAGE FONT SIZE");
    static const char *const page_names[]={"GAUGE PAGE 1","GAUGE PAGE 2","REMOTE I/O","CONFIG"};
    for(unsigned i=0;i<DASH_PAGE_COUNT;i++) {
        int y=94+(int)i*59;
        make_label(font_overlay,page_names[i],65,y+9,133,24,14,C_MUTED);
        config_button(font_overlay,"-",201,y,39,40,font_dialog_change,i*2);
        font_level_text[i]=make_label(font_overlay,"DEFAULT",242,y+9,91,24,14,C_TEXT);
        config_button(font_overlay,"+",339,y,39,40,font_dialog_change,i*2+1);
    }
    config_button(font_overlay,"RESET",105,348,118,42,font_dialog_reset,0);
    lv_obj_t *done=config_button(font_overlay,"DONE",243,348,118,42,font_dialog_close,0);
    lv_obj_set_style_bg_color(done,C_CYAN,0);
    lv_obj_set_style_text_color(lv_obj_get_child(done,0),C_BG,0);
    lv_obj_set_hidden(font_overlay,true);
}

#include "channel_options.inc"

static void build_screen4(void)
{
    lv_obj_t *s = screens[3];
    make_header(s, "GAUGE SETUP");
    make_label(s, "POSITION", 53, 64, 110, 20, 14, C_MUTED);
    slot_dropdown = lv_dropdown_create(s);
    refresh_slot_options();
    lv_obj_set_pos(slot_dropdown, 170, 60);
    lv_obj_set_size(slot_dropdown, 239, 38);
    lv_obj_add_event_cb(slot_dropdown, slot_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(slot_dropdown, dropdown_opened, LV_EVENT_READY, NULL);
    make_label(s, "CHANNEL", 53, 110, 110, 20, 14, C_MUTED);
    channel_dropdown = lv_dropdown_create(s);
    lv_dropdown_set_options(channel_dropdown, channel_options);
    lv_obj_set_pos(channel_dropdown, 170, 105);
    lv_obj_set_size(channel_dropdown, 239, 38);
    lv_obj_add_event_cb(channel_dropdown, channel_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(channel_dropdown, dropdown_opened, LV_EVENT_READY, NULL);

    const char *section_names[3] = {"COLORS", "ALARMS", "RANGE"};
    for (int i = 0; i < 3; ++i)
        section_buttons[i] = config_button(s, section_names[i], 58 + i * 118, 157, 110, 38, section_changed, i);
    for (int i = 0; i < 3; ++i) section_panels[i] = make_section_panel(s);

    const char *color_names[5] = {"NORMAL", "WARN LOW", "DANGER LOW", "WARN HIGH", "DANGER HIGH"};
    for (int i = 0; i < 5; ++i) {
        int y = 3 + i * 36;
        make_label(section_panels[0], color_names[i], 12, y + 8, 176, 24, 14, C_MUTED);
        color_buttons[i] = config_button(section_panels[0], "TAP TO CHANGE", 198, y, 174, 34, color_changed, i);
        color_text[i] = lv_obj_get_child(color_buttons[i], 0);
    }

    low_toggle = config_button(section_panels[1], "LOW OFF", 58, 0, 132, 34, toggle_changed, 0);
    high_toggle = config_button(section_panels[1], "HIGH OFF", 216, 0, 132, 34, toggle_changed, 1);
    const char *alarm_names[4] = {"WARN LOW", "DANGER LOW", "WARN HIGH", "DANGER HIGH"};
    for (int i = 0; i < 4; ++i) {
        int y = 40 + i * 36;
        make_label(section_panels[1], alarm_names[i], 2, y + 5, 138, 24, 14, C_MUTED);
        config_button(section_panels[1], "-", 146, y, 40, 32, threshold_changed, i * 2);
        threshold_values[i] = make_label(section_panels[1], "", 191, y + 4, 90, 25, 16, C_TEXT);
        config_button(section_panels[1], "+", 288, y, 40, 32, threshold_changed, i * 2 + 1);
    }

    make_label(section_panels[2], "UNITS", 12, 8, 130, 24, 14, C_MUTED);
    unit_button = config_button(section_panels[2], "", 146, 0, 182, 34, unit_changed, 0);
    const char *range_names[2] = {"DISPLAY MIN", "DISPLAY MAX"};
    for (int i = 0; i < 2; ++i) {
        int y = 42 + i * 65;
        make_label(section_panels[2], range_names[i], 0, y + 5, 146, 24, 14, C_MUTED);
        config_button(section_panels[2], "-", 146, y, 40, 36, range_changed, i * 2);
        range_values[i] = make_label(section_panels[2], "", 191, y + 4, 90, 28, 16, C_TEXT);
        config_button(section_panels[2], "+", 288, y, 40, 36, range_changed, i * 2 + 1);
    }
    config_button(section_panels[2], "PAGE FONTS", 146, 154, 182, 34, font_dialog_open, 0);
    lv_obj_t *ota = config_button(s, "ENABLE OTA", 163, 402, 140, 30,
                                  ota_button_event, 0);
    lv_obj_set_style_bg_color(ota, C_ORANGE, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(ota, 0), C_BG, 0);
    refresh_config_editor();
    build_font_dialog(s);
}

static void gesture_event(lv_event_t *e)
{
    if(atomic_load(&ota_active)||splash_visible||pending_page>=0)return;
    (void)e;
    touch_down=false;tap_pending=false;
    if(ble_config_pairing_code()) return;
    if(active_view()==DASH_VIEW_CONFIG && font_overlay && !lv_obj_is_hidden(font_overlay)) return;
    lv_indev_t *indev=lv_indev_get_act();
    if(!indev)return;
    lv_dir_t dir=lv_indev_get_gesture_dir(indev);
    if(dir!=LV_DIR_LEFT && dir!=LV_DIR_RIGHT)return;
    pending_page=(int)dash_layout_next(&layout,(unsigned)active_screen,dir==LV_DIR_LEFT?1:-1);
    dash_health_request((unsigned)pending_page);
    /* Consume the moving touch before a new screen can receive a click. */
    lv_indev_wait_release(indev);
}

/* Gauge pages contain only readouts. Root captures a complete touch;
 * dragging, a long press, or a page transition cancels any tap sequence. */
static void gauge_touch_event(lv_event_t *e) {
    if(atomic_load(&ota_active))return;
    if(active_screen>=layout.count || splash_visible || pending_page>=0)return;
    lv_event_code_t code=lv_event_get_code(e);
    lv_indev_t *indev=lv_indev_get_act();
    if(!indev)return;
    uint32_t now=(uint32_t)(esp_timer_get_time()/1000);
    lv_point_t pt;lv_indev_get_point(indev,&pt);
    if(code==LV_EVENT_PRESSED){
        touch_down=true;touch_moved=false;press_point=pt;press_ms=now;
    } else if(code==LV_EVENT_PRESSING || code==LV_EVENT_RELEASED){
        if(!touch_down)return;
        if(LV_ABS(pt.x-press_point.x)>18 || LV_ABS(pt.y-press_point.y)>18)touch_moved=true;
        if(code==LV_EVENT_RELEASED){
            touch_down=false;
            if(touch_moved || now-press_ms>250){tap_pending=false;return;}
            if(tap_pending && now-tap_ms<=350){dash_brightness_toggle();settings_changed();tap_pending=false;}
            else {tap_pending=true;tap_ms=now;}
        }
    } else {touch_down=false;tap_pending=false;}
}
static void enable_gauge_touch(lv_obj_t *s){
    for(uint32_t i=0;i<lv_obj_get_child_count(s);i++){
        lv_obj_t *child=lv_obj_get_child(s,i);
        lv_obj_set_clickable(child,false);lv_obj_set_scrollable(child,false);
    }
    lv_obj_set_clickable(s,true);
    lv_obj_set_scrollable(s,false);
    lv_obj_add_event_cb(s,gauge_touch_event,LV_EVENT_PRESSED,NULL);
    lv_obj_add_event_cb(s,gauge_touch_event,LV_EVENT_PRESSING,NULL);
    lv_obj_add_event_cb(s,gauge_touch_event,LV_EVENT_RELEASED,NULL);
    lv_obj_add_event_cb(s,gauge_touch_event,LV_EVENT_PRESS_LOST,NULL);
}
static void apply_brightness(void){
    brightness_prefs_t b;dash_brightness_get(&b);
    int next=b.active?b.night:b.day;
    if(next!=applied_brightness && bsp_display_brightness_set(next)==ESP_OK)applied_brightness=next;
}
static void apply_unit_layout(dash_view_t view,unsigned i,uint8_t placement){
    if(last_placement[view][i]==placement)return;
    last_placement[view][i]=placement;
    bool is_bar=view==DASH_VIEW_FOUR;
    bool separate=placement==UNIT_BELOW || (placement==UNIT_ORIGINAL && !is_bar);
    if(view==DASH_VIEW_TWO){
        lv_obj_set_hidden(slot_units[i],!separate);
        lv_obj_set_y(slot_units[i],i==0?154:placement==UNIT_BELOW?364:278);
    }else if(is_bar){
        int y=72+(int)i*84;
        lv_obj_set_hidden(bar_units[i],!separate);
        lv_obj_set_y(bar_values[i],y-17);
        lv_obj_set_height(bar_values[i],separate?38:62);
        for(unsigned j=0;j<font_label_count;j++)if(font_labels[j].label==bar_values[i]){
            font_labels[j].max_h=separate?38:62;apply_label_font(&font_labels[j]);break;
        }
    }else{
        arc_widgets_t *w=view==DASH_VIEW_ONE?&single:&triple[i];
        lv_obj_set_hidden(w->unit,!separate);
    }
}
static void render_active_gauges(void){
    if(active_screen>=layout.count)return;
    dash_view_t view=active_view();
    bool is_bar=view==DASH_VIEW_FOUR;
    char buf[64];
    for(unsigned i=0;i<layout.gauges[active_screen];i++){
        unsigned slot=(unsigned)dash_layout_slot((unsigned)active_screen,i);
        gauge_config_t cfg;slot_prefs_t prefs;
        float value=NAN;
        if(runtime[i].initialized){
            cfg=runtime[i].config;prefs=runtime[i].prefs;value=runtime[i].filtered;
        }else dash_slot_snapshot(slot,&cfg,&prefs);
        uint32_t rgb=isfinite(value)?dash_palette_rgb(reading_colors[i]):0x8795A4;
        lv_color_t color=lv_color_hex(rgb);
        bool color_changed=color_cache[view][i]!=rgb;
        color_cache[view][i]=rgb;
        uint8_t placement=prefs.gauge.placement;
        apply_unit_layout(view,i,placement);
        bool beside=placement==UNIT_BESIDE || (placement==UNIT_ORIGINAL && is_bar);
        dash_format_reading(buf,sizeof(buf),&cfg,&prefs.gauge,value,beside&&placement!=UNIT_ORIGINAL);
        if(placement==UNIT_ORIGINAL && is_bar && isfinite(value) && gauge_unit(&cfg)[0]){
            size_t len=strlen(buf);snprintf(buf+len,sizeof(buf)-len," %s",gauge_unit(&cfg));
        }
        const char *unit=placement==UNIT_ORIGINAL?gauge_unit(&cfg):dash_display_unit(&cfg);
        int pct=gauge_percent(&cfg,value);
        uint8_t fill=dash_fill_get(slot);
        bool direction_changed=last_fill[view][i]!=fill;
        last_fill[view][i]=fill;
        if(is_bar){
            set_fitted_text(bar_titles[i],prefs.title);
            set_fitted_text(bar_values[i],buf);set_fitted_text(bar_units[i],unit);
            if(color_changed)lv_obj_set_style_bg_color(bars[i],color,LV_PART_INDICATOR);
            if(direction_changed || pct!=bar_pct_cache[i]){
                bar_pct_cache[i]=pct;
                /* Set the unconstrained endpoint first when changing direction. */
                if(fill==DASH_FILL_RIGHT){
                    lv_bar_set_value(bars[i],100,LV_ANIM_OFF);
                    lv_bar_set_start_value(bars[i],100-pct,LV_ANIM_OFF);
                }else{
                    lv_bar_set_start_value(bars[i],0,LV_ANIM_OFF);
                    lv_bar_set_value(bars[i],pct,LV_ANIM_OFF);
                }
            }
        }else{
            arc_widgets_t w=view==DASH_VIEW_TWO?
              (arc_widgets_t){i==0?rpm_arc:boost_arc,i==0?rpm_value:boost_value,slot_units[i],slot_titles[i]}:
              view==DASH_VIEW_ONE?single:triple[i];
            set_fitted_text(w.value,buf);set_fitted_text(w.title,prefs.title);set_fitted_text(w.unit,unit);
            if(color_changed){lv_obj_set_style_text_color(w.title,color,0);
                lv_obj_set_style_arc_color(w.arc,color,LV_PART_INDICATOR);}
            if(direction_changed)lv_arc_set_mode(w.arc,
                dash_fill_arc_reverse(view,i,fill)?LV_ARC_MODE_REVERSE:LV_ARC_MODE_NORMAL);
            if(direction_changed || arc_pct_cache[view][i]!=pct){
                arc_pct_cache[view][i]=pct;lv_arc_set_value(w.arc,pct);
            }
        }
    }
}
/* Screen ownership: an active root plus at most one inactive reusable root.
 * All operations here run under the BSP lock, never from an input callback. */
static unsigned cached_mask(void){
    unsigned mask=0;
    for(unsigned i=0;i<DASH_VIEW_COUNT;i++)if(screens[i])mask|=1u<<i;
    return mask;
}
static void forget_template(dash_view_t view){
    /* Remove font registry entries BEFORE recursive deletion, even if LVGL
       later reuses the same addresses. No reference survives eviction. */
    unsigned keep=0;
    for(unsigned i=0;i<font_label_count;i++)
        if(font_labels[i].page!=view)font_labels[keep++]=font_labels[i];
    font_label_count=keep;
    if(view==DASH_VIEW_CONFIG){
        lv_dropdown_close(slot_dropdown);lv_dropdown_close(channel_dropdown);
        slot_dropdown=channel_dropdown=font_overlay=NULL;
        memset(font_level_text,0,sizeof(font_level_text));
        memset(section_buttons,0,sizeof(section_buttons));memset(section_panels,0,sizeof(section_panels));
        memset(color_buttons,0,sizeof(color_buttons));memset(color_text,0,sizeof(color_text));
        low_toggle=high_toggle=unit_button=NULL;
        memset(threshold_values,0,sizeof(threshold_values));memset(range_values,0,sizeof(range_values));
    }else if(view==DASH_VIEW_IO){
        memset(io_buttons,0,sizeof(io_buttons));memset(io_button_labels,0,sizeof(io_button_labels));
    }else if(view==DASH_VIEW_TWO){
        rpm_arc=boost_arc=rpm_value=boost_value=NULL;
        memset(slot_titles,0,sizeof(slot_titles));memset(slot_units,0,sizeof(slot_units));
    }else if(view==DASH_VIEW_FOUR){
        memset(bars,0,sizeof(bars));memset(bar_titles,0,sizeof(bar_titles));
        memset(bar_values,0,sizeof(bar_values));memset(bar_units,0,sizeof(bar_units));
    }else if(view==DASH_VIEW_ONE)memset(&single,0,sizeof(single));
    else if(view==DASH_VIEW_THREE)memset(triple,0,sizeof(triple));
    status_label[view]=NULL;
    lv_obj_delete(screens[view]);screens[view]=NULL;
}
static bool ensure_screen(dash_view_t view){
    if(screens[view])return true;
    int displayed=-1;
    for(unsigned i=0;i<DASH_VIEW_COUNT;i++)
        if(screens[i] && screens[i]==lv_screen_active())displayed=(int)i;
    int victim=dash_screen_cache_victim(cached_mask(),displayed,view);
    if(victim>=0)forget_template((dash_view_t)victim);
    if(dash_screen_cache_count(cached_mask())>=DASH_SCREEN_CACHE_LIMIT)return false;
    lv_obj_t *root=lv_obj_create(NULL);
    if(!root)return false;
    screens[view]=root;building_page=(uint8_t)view;
    applied_fonts[view]=255;status_cache[view]=-1;
    memset(last_placement[view],255,sizeof(last_placement[view]));
    memset(last_fill[view],255,sizeof(last_fill[view]));
    memset(arc_pct_cache[view],255,sizeof(arc_pct_cache[view]));
    memset(color_cache[view],255,sizeof(color_cache[view]));
    if(view==DASH_VIEW_FOUR)memset(bar_pct_cache,255,sizeof(bar_pct_cache));
    style_screen(root);lv_obj_add_event_cb(root,gesture_event,LV_EVENT_GESTURE,NULL);
    switch(view){
    case DASH_VIEW_TWO:build_screen1();break;
    case DASH_VIEW_FOUR:build_screen2();break;
    case DASH_VIEW_IO:build_screen3();break;
    case DASH_VIEW_CONFIG:build_screen4();break;
    case DASH_VIEW_ONE:build_single();break;
    case DASH_VIEW_THREE:build_triple();break;
    default:return false;
    }
    if(gauge_view(view))enable_gauge_touch(root);
    return true;
}
static void refresh_active_status(bool connected){
    dash_view_t view=active_view();
    if(!status_label[view] || status_cache[view]==(int)connected)return;
    status_cache[view]=(int)connected;
    set_fitted_text(status_label[view],connected?"CAN LIVE":"NO CAN");
    lv_obj_set_style_text_color(status_label[view],connected?C_GREEN:C_ORANGE,0);
}
static void refresh_active_io(void){
    if(active_view()!=DASH_VIEW_IO)return;
    char buf[64];
    for(unsigned i=0;i<REMOTE_IO_OUTPUT_COUNT;i++){
        bool on=remote_io_get_output((uint8_t)i);
        /* Set even on first entry after reconstruction; text comparison is cheap. */
        snprintf(buf,sizeof(buf),"AUX %u\n%s",i+1,on?"ON":"OFF");
        if(on==output_state_cache[i] && !strcmp(lv_label_get_text(io_button_labels[i]),buf))continue;
        output_state_cache[i]=on;
        set_fitted_text(io_button_labels[i],buf);
        lv_obj_set_style_border_color(io_buttons[i],on?C_GREEN:lv_color_hex(0x455362),0);
        lv_obj_set_style_bg_color(io_buttons[i],on?lv_color_hex(0x123B32):lv_color_hex(0x202B36),0);
    }
}
static void sample_active_gauges(const ecu_data_t *d,uint32_t now){
    if((unsigned)active_screen>=layout.count)return;
    for(unsigned i=0;i<layout.gauges[active_screen];i++){
        unsigned slot=(unsigned)dash_layout_slot((unsigned)active_screen,i);
        gauge_config_t cfg;slot_prefs_t prefs;dash_slot_snapshot(slot,&cfg,&prefs);
        float raw=gauge_convert(&cfg,gauge_channel_read(cfg.channel,d));
        dash_filter_and_alarm(&runtime[i],&cfg,&prefs,d,&engine_runtime,raw,now,&reading_colors[i]);
    }
}
static bool activate_page(const dash_layout_t *next,unsigned page,const ecu_data_t *d,uint32_t now){
    dash_view_t old=active_view(),view=dash_layout_view(next,page);
    if(!ensure_screen(view)){dash_health_failure();return false;}
    if(old==DASH_VIEW_CONFIG && view!=old){
        lv_dropdown_close(slot_dropdown);lv_dropdown_close(channel_dropdown);
    }
    bool reset=page!=(unsigned)active_screen || old!=view;
    layout=*next;active_screen=(int)page;
    dash_startup_observe(page,now);
    touch_down=false;tap_pending=false;
    if(reset)memset(runtime,0,sizeof(runtime));
    ble_config_allow_pairing(active_view()==DASH_VIEW_CONFIG);
    if(view==DASH_VIEW_CONFIG){refresh_slot_options();refresh_config_editor();}
    apply_page_fonts();
    sample_active_gauges(d,now);render_active_gauges();
    refresh_active_status(d->ecu_connected);refresh_active_io();
    /* No animation. Rendering is owned by the normal LVGL refresh task. */
    if(lv_screen_active()!=screens[view])lv_scr_load(screens[view]);
    lv_obj_invalidate(screens[view]);
    dash_health_loaded(page);
    dash_health_sample(cached_mask());
    last_sample_ms=last_health_ms=now;
    return true;
}
static bool sync_navigation(const ecu_data_t *d,uint32_t now){
    dash_layout_t next;dash_layout_get(&next);
    bool changed=layout.count!=next.count || memcmp(layout.gauges,next.gauges,sizeof(layout.gauges)) ||
        memcmp(layout.extra_fonts,next.extra_fonts,sizeof(layout.extra_fonts));
    int request=pending_page;pending_page=-1;
    if(!changed && request<0)return false;
    unsigned page=request<0?(unsigned)active_screen:(unsigned)request;
    if(changed){
        page=dash_layout_remap(&layout,&next,page);
        if(request<0 || page!=(unsigned)request)dash_health_request(page);
    }
    return activate_page(&next,page,d,now);
}
static void display_refreshed(lv_event_t *event){
    (void)event;
    /* REFRESH_READY means LVGL rendered and submitted flush calls, not proof
       of panel scanout. Don't count splash or OTA blank as gauge transitions. */
    if(ui_ready && !splash_visible && !atomic_load(&ota_active))dash_health_refreshed();
}
static void refresh_pairing_overlay(void) {
    uint32_t code=ble_config_pairing_code();
    if(code==shown_code)return;
    shown_code=code;
    if(!code){if(pairing_overlay)lv_obj_set_hidden(pairing_overlay,true);return;}
    if(!pairing_overlay){
        pairing_overlay=lv_obj_create(lv_layer_top());
        lv_obj_set_size(pairing_overlay,338,164);lv_obj_center(pairing_overlay);
        lv_obj_set_style_bg_color(pairing_overlay,C_BG,0);
        lv_obj_set_style_bg_opa(pairing_overlay,LV_OPA_COVER,0);
        lv_obj_set_style_border_color(pairing_overlay,C_CYAN,0);
        lv_obj_set_style_border_width(pairing_overlay,2,0);
        lv_obj_set_scrollable(pairing_overlay,false);
        lv_obj_set_clickable(pairing_overlay,true);
        pairing_label=lv_label_create(pairing_overlay);
        lv_obj_set_style_text_color(pairing_label,C_TEXT,0);
        lv_obj_set_style_text_font(pairing_label,&lv_font_montserrat_20,0);
        lv_obj_set_style_text_align(pairing_label,LV_TEXT_ALIGN_CENTER,0);
        lv_obj_center(pairing_label);
    }
    char text[80];
    snprintf(text,sizeof(text),"Bluetooth pairing\n%06lu\nEnter on your phone",(unsigned long)code);
    lv_label_set_text(pairing_label,text);lv_obj_center(pairing_label);
    lv_obj_set_hidden(pairing_overlay,false);
}
bool dash_ui_finish_splash(void)
{
    if (!splash_visible) return true;
    /* This function is called by app_main; synchronize with the BSP LVGL task. */
    if (bsp_display_lock(1000) != ESP_OK) {dash_health_lock_timeout();return false;}
    if (splash_visible) {
        ecu_data_t d;uint32_t now=(uint32_t)(esp_timer_get_time()/1000);
        ecu_data_snapshot(&d,now);dash_engine_update(&engine_runtime,d.rpm,now);
        dash_health_request((unsigned)active_screen);
        if(!activate_page(&layout,(unsigned)active_screen,&d,now)){bsp_display_unlock();return false;}
        splash_visible = false;
        if (splash_screen != NULL) {
            lv_obj_delete(splash_screen);
            splash_screen = NULL;
        }
        /* Refresh the first gauge screen synchronously before app_main can
           mark the pending OTA image valid. Keep the existing display lock. */
        lv_refr_now(lv_display_get_default());
        dash_health_sample(cached_mask());
    }
    bsp_display_unlock();
    return true;
}

esp_err_t dash_ui_create(void)
{
    C_BG = lv_color_hex(0x080D13);
    C_PANEL = lv_color_hex(0x26313D);
    C_TEXT = lv_color_hex(0xF2F6FA);
    C_MUTED = lv_color_hex(0x8795A4);
    C_CYAN = lv_color_hex(0x25C9E8);
    C_ORANGE = lv_color_hex(0xFF9B42);
    C_GREEN = lv_color_hex(0x43D18B);

    /* All LVGL calls must be protected from the BSP LVGL task. */
    esp_err_t err = ESP_ERR_TIMEOUT;
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        err = bsp_display_lock(1000);
        if (err == ESP_OK) break;
    }
    if (err != ESP_OK) return err;

    /* Extend LVGL's separate TLSF heap before allocating any templates.
       If PSRAM cannot provide the pool, keep the normal OTA rejection path. */
    err = dash_lvgl_extend_pool();
    if (err != ESP_OK) {
        bsp_display_unlock();
        return err;
    }

    /* Full 466x466 image stored in firmware flash. */
    splash_screen = lv_obj_create(NULL);
    style_screen(splash_screen);
    lv_obj_t *logo = lv_image_create(splash_screen);
    lv_image_set_src(logo, &dash_splash_image);
    lv_obj_set_pos(logo, 0, 0);
    lv_scr_load(splash_screen);
    splash_visible = true;

    dash_layout_get(&layout);active_screen=(int)dash_startup_page();
    if(!ensure_screen(active_view())){
        dash_health_failure();bsp_display_unlock();return ESP_ERR_NO_MEM;
    }
    apply_page_fonts();
    lv_display_add_event_cb(lv_display_get_default(),display_refreshed,LV_EVENT_REFR_READY,NULL);
    ui_ready=true;
    dash_health_sample(cached_mask());

    /* The panel is still OFF. Render the complete splash before sending the
       brightness/display-on commands; the SPI polling commands drain the
       queued color transfers before revealing the panel. */
    lv_obj_invalidate(splash_screen);
    lv_refr_now(lv_display_get_default());
    apply_brightness();
    err = dash_bsp_display_reveal();
    bsp_display_unlock();
    return err;
}

void dash_ui_update(void)
{
    if (!ui_ready || splash_visible || atomic_load(&ota_active)) return;
    uint32_t now=(uint32_t)(esp_timer_get_time()/1000);
    if (bsp_display_lock(20) != ESP_OK) {dash_health_lock_timeout();return;}
    dash_startup_observe((unsigned)active_screen,now);
    /* Fast navigation polling; preserve the 10 Hz gauge processing cadence. */
    bool sample=now-last_sample_ms>=100u;
    dash_layout_t pending;dash_layout_get(&pending);
    bool layout_dirty=memcmp(&layout,&pending,sizeof(layout))!=0;
    if(sample || pending_page>=0 || layout_dirty){
        ecu_data_t d;ecu_data_snapshot(&d,now);
        dash_engine_update(&engine_runtime,d.rpm,now);
        bool switched=sync_navigation(&d,now);
        if(!switched && sample){
            last_sample_ms=now;
            apply_page_fonts();sample_active_gauges(&d,now);render_active_gauges();
            refresh_active_status(d.ecu_connected);refresh_active_io();
        }
    }
    apply_brightness();refresh_pairing_overlay();
    if(ble_config_take_update() && active_view()==DASH_VIEW_CONFIG)refresh_config_editor();
    if(now-last_health_ms>=1000u){last_health_ms=now;dash_health_sample(cached_mask());}
    bsp_display_unlock();
}
