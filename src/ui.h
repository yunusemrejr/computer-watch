#ifndef CW_UI_H
#define CW_UI_H

#include "telemetry.h"
#include "widgets.h"
#include <gtk/gtk.h>

typedef struct {
    GtkWidget  *window;
    GtkWidget  *notebook;
    cw_state_t  state;

    bool        paused;
    bool        show_explanations;
    guint       interval_ms;
    guint       timer_id;

    /* Toolbar controls */
    GtkWidget  *btn_pause;
    GtkWidget  *btn_explain;
    GtkWidget  *lbl_uptime;
    GtkWidget  *lbl_footer_status;

    /* Explanation boxes (toggled by Dummy-Friendly Guide button) */
    GtkWidget  *explain_boxes[12];
    int         explain_count;

    /* Tab 1: Overview */
    GtkWidget  *ov_health_banner;
    GtkWidget  *ov_health_label;
    cw_scope_t *ov_cpu_scope;
    cw_donut_t *ov_ram_donut;
    cw_ledbar_t *ov_gpu_bar;
    cw_ledbar_t *ov_bat_bar;
    cw_ledbar_t *ov_disk_bar;
    GtkWidget  *ov_cpu_summary;
    GtkWidget  *ov_ram_summary;
    GtkWidget  *ov_net_summary;
    GtkWidget  *ov_sys_summary;

    /* Tab 2: CPU */
    cw_scope_t    *cpu_scope;
    cw_coregrid_t *cpu_grid;
    GtkWidget     *cpu_model_lbl;
    GtkWidget     *cpu_stats_lbl;
    GtkWidget     *cpu_expert_lbl;

    /* Tab 3: Memory */
    cw_scope_t  *mem_scope;
    cw_donut_t  *mem_donut;
    cw_ledbar_t *mem_used_bar;
    cw_ledbar_t *mem_cache_bar;
    cw_ledbar_t *mem_swap_bar;
    GtkWidget   *mem_details_lbl;

    /* Tab 4: GPU & Display */
    cw_scope_t  *gpu_scope;
    cw_ledbar_t *gpu_busy_bar;
    cw_ledbar_t *gpu_vram_bar;
    GtkWidget   *gpu_details_lbl;
    GtkWidget   *disp_list_box;

    /* Tab 5: Storage */
    cw_scope_t *disk_scope;
    GtkWidget  *disk_hw_box;
    GtkWidget  *disk_mounts_box;

    /* Tab 6: Network, Wi-Fi & VPN */
    cw_scope_t *net_scope;
    GtkWidget  *net_vpn_banner;
    GtkWidget  *net_vpn_lbl;
    GtkWidget  *net_proxy_lbl;
    GtkWidget  *net_ifaces_box;

    /* Tab 7: Power & Thermals */
    cw_donut_t  *bat_donut;
    cw_ledbar_t *bat_health_bar;
    GtkWidget   *bat_details_lbl;
    GtkWidget   *thermals_box;
    GtkWidget   *fans_box;

    /* Tab 8: Input & Peripherals */
    GtkWidget *inputs_box;
    GtkWidget *usb_box;
    GtkWidget *sysinfo_box;
} cw_app_t;

cw_app_t *cw_app_create(void);
void      cw_app_refresh(cw_app_t *app);
void      cw_app_destroy(cw_app_t *app);

/* Helpers shared with ui_tabs.c */
GtkWidget *cw_make_card(const char *title, GtkWidget **body_out);
GtkWidget *cw_make_explain(cw_app_t *app, const char *text);
GtkWidget *cw_make_scrolled(GtkWidget *child);
void       cw_clear_container(GtkWidget *box);

/* Tabs 4-8 builders & updaters */
GtkWidget *cw_build_tab_gpu(cw_app_t *app);
GtkWidget *cw_build_tab_storage(cw_app_t *app);
GtkWidget *cw_build_tab_network(cw_app_t *app);
GtkWidget *cw_build_tab_power(cw_app_t *app);
GtkWidget *cw_build_tab_peripherals(cw_app_t *app);

void cw_update_tab_gpu(cw_app_t *app);
void cw_update_tab_storage(cw_app_t *app);
void cw_update_tab_network(cw_app_t *app);
void cw_update_tab_power(cw_app_t *app);
void cw_update_tab_peripherals(cw_app_t *app);

#endif /* CW_UI_H */
