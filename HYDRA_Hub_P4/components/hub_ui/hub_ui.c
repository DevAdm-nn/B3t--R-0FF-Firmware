#include "hub_ui.h"
#include "lvgl.h"
#include "esp_log.h"
#include <math.h>

static const char *TAG = "UI";

static lv_disp_t *disp;
static lv_obj_t *screen;
static lv_obj_t *tabview;

// Tab references
static lv_obj_t *tab_main;
static lv_obj_t *tab_radar;
static lv_obj_t *tab_ghostesp;
static lv_obj_t *tab_security;
static lv_obj_t *tab_gps;
static lv_obj_t *tab_nodes;
static lv_obj_t *tab_settings;

// Radar canvas
static lv_obj_t *radar_canvas;
static lv_color_t *radar_buf;

// GhostESP labels
static lv_obj_t *ghostesp_mode_label;
static lv_obj_t *ghostesp_status_label;
static lv_obj_t *ghostesp_stats_label;

static void create_main_tab(void) {
    tab_main = lv_tabview_add_tab(tabview, "Main");

    lv_obj_t *label = lv_label_create(tab_main);
    lv_label_set_text(label, "HYDRA Hub P4\nGhostESP Edition v3.0");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
    lv_obj_center(label);

    lv_obj_t *status = lv_label_create(tab_main);
    lv_label_set_text(status, "Status: READY\nSecurity: DISARMED\nGhostESP: Idle");
    lv_obj_align(status, LV_ALIGN_BOTTOM_MID, 0, -20);
}

static void create_radar_tab(void) {
    tab_radar = lv_tabview_add_tab(tabview, "Radar");

    radar_buf = heap_caps_malloc(LV_CANVAS_BUF_SIZE_TRUE_COLOR(240, 240), MALLOC_CAP_DEFAULT);
    radar_canvas = lv_canvas_create(tab_radar);
    lv_canvas_set_buffer(radar_canvas, radar_buf, 240, 240, LV_IMG_CF_TRUE_COLOR);
    lv_obj_center(radar_canvas);

    lv_draw_rect_dsc_t rect_dsc;
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_color = lv_color_black();
    lv_canvas_draw_rect(radar_canvas, 0, 0, 240, 240, &rect_dsc);

    lv_draw_arc_dsc_t arc_dsc;
    lv_draw_arc_dsc_init(&arc_dsc);
    arc_dsc.color = lv_palette_main(LV_PALETTE_GREEN);
    arc_dsc.width = 1;

    for (int r = 30; r <= 120; r += 30) {
        lv_canvas_draw_arc(radar_canvas, 120, 120, r, 0, 360, &arc_dsc);
    }

    lv_obj_t *label = lv_label_create(tab_radar);
    lv_label_set_text(label, "Range: 6m | Security Active");
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, 0);
}

static void create_ghostesp_tab(void) {
    tab_ghostesp = lv_tabview_add_tab(tabview, "GhostESP");

    lv_obj_t *title = lv_label_create(tab_ghostesp);
    lv_label_set_text(title, "GhostESP Tools");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);

    ghostesp_mode_label = lv_label_create(tab_ghostesp);
    lv_label_set_text(ghostesp_mode_label, "Mode: IDLE");
    lv_obj_align(ghostesp_mode_label, LV_ALIGN_TOP_LEFT, 10, 40);

    ghostesp_status_label = lv_label_create(tab_ghostesp);
    lv_label_set_text(ghostesp_status_label, "Status: Ready");
    lv_obj_align(ghostesp_status_label, LV_ALIGN_TOP_LEFT, 10, 60);

    ghostesp_stats_label = lv_label_create(tab_ghostesp);
    lv_label_set_text(ghostesp_stats_label, "Packets: 0\nSecurity: NORMAL");
    lv_obj_align(ghostesp_stats_label, LV_ALIGN_TOP_LEFT, 10, 80);

    // Status indicator
    lv_obj_t *btn = lv_btn_create(tab_ghostesp);
    lv_obj_t *btn_label = lv_label_create(btn);
    lv_label_set_text(btn_label, "WiFi Scan");
    lv_obj_center(btn_label);
    lv_obj_align(btn, LV_ALIGN_BOTTOM_MID, 0, -10);
}

static void create_security_tab(void) {
    tab_security = lv_tabview_add_tab(tabview, "Security");

    lv_obj_t *label = lv_label_create(tab_security);
    lv_label_set_text(label, "Security System\n\nPresent RFID tag to ARM/DISARM");
    lv_obj_center(label);

    lv_obj_t *status = lv_label_create(tab_security);
    lv_label_set_text(status, "Status: DISARMED");
    lv_obj_align(status, LV_ALIGN_BOTTOM_MID, 0, -20);
}

static void create_gps_tab(void) {
    tab_gps = lv_tabview_add_tab(tabview, "GPS");
    lv_obj_t *label = lv_label_create(tab_gps);
    lv_label_set_text(label, "GPS: Searching...");
    lv_obj_center(label);
}

static void create_nodes_tab(void) {
    tab_nodes = lv_tabview_add_tab(tabview, "Nodes");
    lv_obj_t *label = lv_label_create(tab_nodes);
    lv_label_set_text(label, "Connected Nodes:\n- Node 1: ONLINE\n- Node 2: OFFLINE");
    lv_obj_center(label);
}

static void create_settings_tab(void) {
    tab_settings = lv_tabview_add_tab(tabview, "Settings");
    lv_obj_t *label = lv_label_create(tab_settings);
    lv_label_set_text(label, "System Settings\nWiFi: HYDRA_Setup");
    lv_obj_center(label);
}

static void lv_tick_task(void *arg) {
    lv_tick_inc(1);
}

static void ui_task(void *pvParameters) {
    while (1) {
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

void hub_ui_init(void) {
    ESP_LOGI(TAG, "LVGL UI initializing...");

    lv_init();

    const esp_timer_create_args_t periodic_timer_args = {
        .callback = &lv_tick_task,
        .name = "lvgl_tick"
    };
    esp_timer_handle_t periodic_timer;
    esp_timer_create(&periodic_timer_args, &periodic_timer);
    esp_timer_start_periodic(periodic_timer, 1000);

    screen = lv_scr_act();
    tabview = lv_tabview_create(screen, LV_DIR_TOP, 40);

    create_main_tab();
    create_radar_tab();
    create_ghostesp_tab();
    create_security_tab();
    create_gps_tab();
    create_nodes_tab();
    create_settings_tab();

    xTaskCreate(ui_task, "ui_task", 4096, NULL, 5, NULL);

    ESP_LOGI(TAG, "UI ready - 7 tabs including GhostESP");
}

void hub_ui_update_radar(radar_target_t *targets, int count, bool armed) {
    if (!radar_canvas) return;

    lv_draw_rect_dsc_t clear_dsc;
    lv_draw_rect_dsc_init(&clear_dsc);
    clear_dsc.bg_color = lv_color_black();
    lv_canvas_draw_rect(radar_canvas, 0, 0, 240, 240, &clear_dsc);

    lv_draw_arc_dsc_t arc_dsc;
    lv_draw_arc_dsc_init(&arc_dsc);
    arc_dsc.color = armed ? lv_palette_main(LV_PALETTE_RED) : lv_palette_main(LV_PALETTE_GREEN);
    arc_dsc.width = 1;

    for (int r = 30; r <= 120; r += 30) {
        lv_canvas_draw_arc(radar_canvas, 120, 120, r, 0, 360, &arc_dsc);
    }

    lv_draw_rect_dsc_t hub_dsc;
    lv_draw_rect_dsc_init(&hub_dsc);
    hub_dsc.bg_color = lv_palette_main(LV_PALETTE_BLUE);
    lv_canvas_draw_rect(radar_canvas, 118, 118, 4, 4, &hub_dsc);

    for (int i = 0; i < count; i++) {
        int px = 120 + (int)(targets[i].x * 20);
        int py = 120 - (int)(targets[i].y * 20);

        lv_draw_rect_dsc_t target_dsc;
        lv_draw_rect_dsc_init(&target_dsc);

        if (targets[i].distance < 1.5f && armed) {
            target_dsc.bg_color = lv_palette_main(LV_PALETTE_RED);
        } else {
            target_dsc.bg_color = lv_palette_main(LV_PALETTE_YELLOW);
        }

        lv_canvas_draw_rect(radar_canvas, px - 3, py - 3, 6, 6, &target_dsc);
    }
}

void hub_ui_update_ghostesp_status(const char *status) {
    if (ghostesp_stats_label) {
        lv_label_set_text(ghostesp_stats_label, status);
    }
}

void hub_ui_ghostesp_update_mode(const char *mode, bool active) {
    if (ghostesp_mode_label) {
        lv_label_set_text_fmt(ghostesp_mode_label, "Mode: %s", mode);
    }
    if (ghostesp_status_label) {
        lv_label_set_text(ghostesp_status_label, active ? "Status: ACTIVE" : "Status: Idle");
    }
}

void hub_ui_ghostesp_update_stats(int packets, const char *security_status) {
    if (ghostesp_stats_label) {
        lv_label_set_text_fmt(ghostesp_stats_label, "Packets: %d\nSecurity: %s", 
                              packets, security_status);
    }
}

void hub_ui_update_gps(float lat, float lon, bool fix) {
    // Update GPS tab
}

void hub_ui_update_firmware_status(const char *status) {
    ESP_LOGI(TAG, "Firmware: %s", status);
}

void hub_ui_show_message(const char *msg) {
    ESP_LOGI(TAG, "UI Msg: %s", msg);
}

void hub_ui_next_tab(void) {
    lv_tabview_set_act(tabview, lv_tabview_get_tab_act(tabview) + 1, LV_ANIM_ON);
}

void hub_ui_prev_tab(void) {
    lv_tabview_set_act(tabview, lv_tabview_get_tab_act(tabview) - 1, LV_ANIM_ON);
}

void hub_ui_select_tab(uint8_t tab) {
    lv_tabview_set_act(tabview, tab, LV_ANIM_ON);
}
