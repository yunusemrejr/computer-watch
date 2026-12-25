#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

GtkWidget *cw_make_card(const char *title, GtkWidget **body_out) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(box), "cw-card");

    if (title && *title) {
        GtkWidget *lbl = gtk_label_new(title);
        gtk_widget_set_halign(lbl, GTK_ALIGN_START);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "cw-section-title");
        gtk_box_pack_start(GTK_BOX(box), lbl, FALSE, FALSE, 0);
    }

    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start(GTK_BOX(box), body, TRUE, TRUE, 0);
    if (body_out) *body_out = body;
    return box;
}

GtkWidget *cw_make_explain(cw_app_t *app, const char *text) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(box), "cw-explain");
    GtkWidget *lbl = gtk_label_new(text);
    gtk_label_set_line_wrap(GTK_LABEL(lbl), TRUE);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(box), lbl, TRUE, TRUE, 0);
    if (app->explain_count < 12) {
        app->explain_boxes[app->explain_count++] = box;
    }
    return box;
}

GtkWidget *cw_make_scrolled(GtkWidget *child) {
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sw), child);
    return sw;
}

void cw_clear_container(GtkWidget *box) {
    GList *children = gtk_container_get_children(GTK_CONTAINER(box));
    for (GList *l = children; l != NULL; l = l->next) {
        gtk_widget_destroy(GTK_WIDGET(l->data));
    }
    g_list_free(children);
}

static GtkWidget *make_tab_label(cw_icon_kind_t icon, const char *text) {
    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    GtkWidget *ic   = cw_icon_widget_new(icon, 14);
    GtkWidget *lbl  = gtk_label_new(text);
    gtk_widget_set_valign(ic, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(hbox), ic, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hbox), lbl, FALSE, FALSE, 0);
    gtk_widget_show_all(hbox);
    return hbox;
}

/* ==================== Tab 1: Overview ==================== */

static GtkWidget *build_tab_overview(cw_app_t *app) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);

    /* Health Verdict Banner */
    app->ov_health_banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(app->ov_health_banner), "cw-status-ok");
    app->ov_health_label = gtk_label_new("Checking system vitals...");
    gtk_label_set_xalign(GTK_LABEL(app->ov_health_label), 0.0f);
    gtk_box_pack_start(GTK_BOX(app->ov_health_banner), app->ov_health_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(root), app->ov_health_banner, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(root),
        cw_make_explain(app,
            "Overview shows your computer's live pulse at a glance. Everything here is read-only and temporary — "
            "nothing is saved to disk when you close Computer Watch. Click any tab above to inspect a component in detail."),
        FALSE, FALSE, 0);

    /* Top Row: CPU Live Oscilloscope (2/3) + RAM Donut Gauge (1/3) */
    GtkWidget *top_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(top_grid), 10);
    gtk_grid_set_row_spacing(GTK_GRID(top_grid), 10);

    GtkWidget *cpu_body = NULL;
    GtkWidget *cpu_card = cw_make_card("Processor Activity (Live 2-Minute Pulse)", &cpu_body);
    gtk_widget_set_hexpand(cpu_card, TRUE);
    gtk_widget_set_vexpand(cpu_card, TRUE);
    app->ov_cpu_scope = cw_scope_new(&app->state.cpu.history, (cw_rgb_t){0.18, 0.90, 0.54}, "CPU Load",
                                     NULL, (cw_rgb_t){0, 0, 0}, NULL, "%", 100.0, 220);
    gtk_widget_set_vexpand(app->ov_cpu_scope->area, TRUE);
    gtk_box_pack_start(GTK_BOX(cpu_body), app->ov_cpu_scope->area, TRUE, TRUE, 0);
    app->ov_cpu_summary = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->ov_cpu_summary), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(app->ov_cpu_summary), "cw-kv-key");
    gtk_box_pack_start(GTK_BOX(cpu_body), app->ov_cpu_summary, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(top_grid), cpu_card, 0, 0, 2, 1);

    GtkWidget *ram_body = NULL;
    GtkWidget *ram_card = cw_make_card("Memory (RAM)", &ram_body);
    gtk_widget_set_vexpand(ram_card, TRUE);
    app->ov_ram_donut = cw_donut_new((cw_rgb_t){0.10, 0.55, 0.84}, 130);
    gtk_widget_set_halign(app->ov_ram_donut->area, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(ram_body), app->ov_ram_donut->area, TRUE, TRUE, 0);
    app->ov_ram_summary = gtk_label_new("...");
    gtk_label_set_justify(GTK_LABEL(app->ov_ram_summary), GTK_JUSTIFY_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(app->ov_ram_summary), "cw-kv-key");
    gtk_box_pack_start(GTK_BOX(ram_body), app->ov_ram_summary, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(top_grid), ram_card, 2, 0, 1, 1);

    gtk_box_pack_start(GTK_BOX(root), top_grid, TRUE, TRUE, 0);

    /* Bottom Row: Hardware Vitals LED Bars + Network & System Summary */
    GtkWidget *bot_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(bot_grid), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(bot_grid), TRUE);

    GtkWidget *vit_body = NULL;
    GtkWidget *vit_card = cw_make_card("Live Hardware Meters", &vit_body);
    app->ov_gpu_bar  = cw_ledbar_new(true, (cw_rgb_t){0.85, 0.30, 0.40}, 32);
    app->ov_disk_bar = cw_ledbar_new(true, (cw_rgb_t){0.50, 0.72, 0.16}, 32);
    app->ov_bat_bar  = cw_ledbar_new(false, (cw_rgb_t){0.16, 0.72, 0.42}, 32);
    gtk_box_pack_start(GTK_BOX(vit_body), app->ov_gpu_bar->area, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(vit_body), app->ov_disk_bar->area, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(vit_body), app->ov_bat_bar->area, FALSE, FALSE, 2);
    gtk_grid_attach(GTK_GRID(bot_grid), vit_card, 0, 0, 1, 1);

    GtkWidget *net_body = NULL;
    GtkWidget *net_card = cw_make_card("Network, VPN & Machine Summary", &net_body);
    app->ov_net_summary = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->ov_net_summary), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(app->ov_net_summary), TRUE);
    gtk_box_pack_start(GTK_BOX(net_body), app->ov_net_summary, FALSE, FALSE, 2);

    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(net_body), sep, FALSE, FALSE, 4);

    app->ov_sys_summary = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->ov_sys_summary), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(app->ov_sys_summary), TRUE);
    gtk_box_pack_start(GTK_BOX(net_body), app->ov_sys_summary, FALSE, FALSE, 2);
    gtk_grid_attach(GTK_GRID(bot_grid), net_card, 1, 0, 1, 1);

    gtk_box_pack_start(GTK_BOX(root), bot_grid, FALSE, FALSE, 0);
    return cw_make_scrolled(root);
}

/* ==================== Tab 2: Processor (CPU) ==================== */

static GtkWidget *build_tab_cpu(cw_app_t *app) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);

    gtk_box_pack_start(GTK_BOX(root),
        cw_make_explain(app,
            "The Processor (CPU) is your computer's brain. Below you see total activity over the last 2 minutes "
            "and individual bars for every thread. Green is relaxed, amber is busy, red is working at full speed."),
        FALSE, FALSE, 0);

    GtkWidget *top_body = NULL;
    GtkWidget *top_card = cw_make_card("Total Processor Load History", &top_body);
    app->cpu_scope = cw_scope_new(&app->state.cpu.history, (cw_rgb_t){0.18, 0.90, 0.54}, "Total CPU",
                                  NULL, (cw_rgb_t){0, 0, 0}, NULL, "%", 100.0, 165);
    gtk_box_pack_start(GTK_BOX(top_body), app->cpu_scope->area, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), top_card, TRUE, TRUE, 0);

    GtkWidget *core_body = NULL;
    GtkWidget *core_card = cw_make_card("Per-Thread Live Activity", &core_body);
    app->cpu_grid = cw_coregrid_new(&app->state.cpu, 150);
    gtk_box_pack_start(GTK_BOX(core_body), app->cpu_grid->area, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(root), core_card, TRUE, TRUE, 0);

    GtkWidget *info_grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(info_grid), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(info_grid), TRUE);

    GtkWidget *b1 = NULL, *b2 = NULL;
    GtkWidget *c1 = cw_make_card("Processor Identity & Speed", &b1);
    app->cpu_model_lbl = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->cpu_model_lbl), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(app->cpu_model_lbl), TRUE);
    gtk_box_pack_start(GTK_BOX(b1), app->cpu_model_lbl, FALSE, FALSE, 0);
    app->cpu_stats_lbl = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->cpu_stats_lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(b1), app->cpu_stats_lbl, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(info_grid), c1, 0, 0, 1, 1);

    GtkWidget *c2 = cw_make_card("Expert Kernel & Scheduler Metrics", &b2);
    app->cpu_expert_lbl = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->cpu_expert_lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(b2), app->cpu_expert_lbl, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(info_grid), c2, 1, 0, 1, 1);

    gtk_box_pack_start(GTK_BOX(root), info_grid, FALSE, FALSE, 0);
    return cw_make_scrolled(root);
}

/* ==================== Tab 3: Memory (RAM & Swap) ==================== */

static GtkWidget *build_tab_mem(cw_app_t *app) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);

    gtk_box_pack_start(GTK_BOX(root),
        cw_make_explain(app,
            "Memory (RAM) is your computer's short-term workbench where open apps live. "
            "Linux automatically uses spare RAM as File Cache to make apps open faster — cached RAM is instantly freed whenever an app needs it."),
        FALSE, FALSE, 0);

    GtkWidget *sc_body = NULL;
    GtkWidget *sc_card = cw_make_card("RAM & Swap Usage Over Time", &sc_body);
    app->mem_scope = cw_scope_new(&app->state.mem.history, (cw_rgb_t){0.22, 0.74, 0.97}, "RAM",
                                  &app->state.mem.swap_history, (cw_rgb_t){0.96, 0.62, 0.04}, "Swap",
                                  "%", 100.0, 165);
    gtk_box_pack_start(GTK_BOX(sc_body), app->mem_scope->area, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), sc_card, FALSE, FALSE, 0);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);

    GtkWidget *d_body = NULL;
    GtkWidget *d_card = cw_make_card("RAM Fill Level", &d_body);
    app->mem_donut = cw_donut_new((cw_rgb_t){0.10, 0.55, 0.84}, 145);
    gtk_widget_set_halign(app->mem_donut->area, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(d_body), app->mem_donut->area, TRUE, TRUE, 0);
    gtk_grid_attach(GTK_GRID(grid), d_card, 0, 0, 1, 1);

    GtkWidget *b_body = NULL;
    GtkWidget *b_card = cw_make_card("Memory Breakdown & Expert Counters", &b_body);
    gtk_widget_set_hexpand(b_card, TRUE);
    app->mem_used_bar  = cw_ledbar_new(true, (cw_rgb_t){0.10, 0.55, 0.84}, 32);
    app->mem_cache_bar = cw_ledbar_new(false, (cw_rgb_t){0.10, 0.65, 0.62}, 32);
    app->mem_swap_bar  = cw_ledbar_new(true, (cw_rgb_t){0.96, 0.62, 0.04}, 32);
    gtk_box_pack_start(GTK_BOX(b_body), app->mem_used_bar->area, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(b_body), app->mem_cache_bar->area, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(b_body), app->mem_swap_bar->area, FALSE, FALSE, 2);
    app->mem_details_lbl = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->mem_details_lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(b_body), app->mem_details_lbl, FALSE, FALSE, 4);
    gtk_grid_attach(GTK_GRID(grid), b_card, 1, 0, 2, 1);

    gtk_box_pack_start(GTK_BOX(root), grid, FALSE, FALSE, 0);
    return cw_make_scrolled(root);
}

/* ==================== Toolbar Callbacks ==================== */

static void on_pause_toggled(GtkToggleButton *btn, gpointer data) {
    cw_app_t *app = (cw_app_t *)data;
    app->paused = gtk_toggle_button_get_active(btn);
    gtk_button_set_label(GTK_BUTTON(btn), app->paused ? "Resume Live" : "Pause");
}

static void on_clear_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    cw_app_t *app = (cw_app_t *)data;
    cw_state_clear_history(&app->state);
    cw_app_refresh(app);
}

static void on_explain_toggled(GtkToggleButton *btn, gpointer data) {
    cw_app_t *app = (cw_app_t *)data;
    app->show_explanations = gtk_toggle_button_get_active(btn);
    for (int i = 0; i < app->explain_count; i++) {
        if (app->show_explanations) gtk_widget_show(app->explain_boxes[i]);
        else gtk_widget_hide(app->explain_boxes[i]);
    }
}

static gboolean on_tick(gpointer data) {
    cw_app_t *app = (cw_app_t *)data;
    if (!app->paused) {
        cw_state_sample(&app->state);
        cw_app_refresh(app);
    }
    return G_SOURCE_CONTINUE;
}

/* ==================== Live Refresh ==================== */

void cw_app_refresh(cw_app_t *app) {
    const cw_state_t *st = &app->state;
    char buf[512], b1[48], b2[48], b3[48];

    /* Topbar Uptime & Footer */
    cw_format_uptime(st->sys.uptime_sec, b1, sizeof(b1));
    snprintf(buf, sizeof(buf), "Host: %s  |  Uptime: %s", st->sys.hostname, b1);
    gtk_label_set_text(GTK_LABEL(app->lbl_uptime), buf);

    snprintf(buf, sizeof(buf), "Read-Only Live Monitor  |  In-Memory Buffer: %d/%ds  |  %s",
             st->cpu.history.count, CW_HISTORY_LEN, app->paused ? "PAUSED" : "LIVE 1.0s");
    gtk_label_set_text(GTK_LABEL(app->lbl_footer_status), buf);

    /* Tab 1: Overview */
    int hlvl = 0;
    const char *hmsg = cw_health_verdict(st, &hlvl);
    GtkStyleContext *hsc = gtk_widget_get_style_context(app->ov_health_banner);
    gtk_style_context_remove_class(hsc, "cw-status-ok");
    gtk_style_context_remove_class(hsc, "cw-status-warn");
    gtk_style_context_remove_class(hsc, "cw-status-crit");
    gtk_style_context_add_class(hsc, hlvl == 2 ? "cw-status-crit" : (hlvl == 1 ? "cw-status-warn" : "cw-status-ok"));
    snprintf(buf, sizeof(buf), "System Health: %s", hmsg);
    gtk_label_set_text(GTK_LABEL(app->ov_health_label), buf);

    gtk_widget_queue_draw(app->ov_cpu_scope->area);
    snprintf(buf, sizeof(buf), "%s  |  %d threads  |  %.0f MHz  |  Temp: %.1f C",
             st->cpu.model, st->cpu.logical_cores, st->cpu.freq_cur_mhz, st->cpu.temp_c);
    gtk_label_set_text(GTK_LABEL(app->ov_cpu_summary), buf);

    snprintf(b1, sizeof(b1), "%.0f%%", st->mem.used_pct);
    cw_format_bytes(st->mem.used_kb * 1024ULL, b2, sizeof(b2));
    cw_format_bytes(st->mem.total_kb * 1024ULL, b3, sizeof(b3));
    cw_donut_set(app->ov_ram_donut, st->mem.used_pct, b1, "RAM Used");
    snprintf(buf, sizeof(buf), "%s used of %s\nSwap: %.0f%%", b2, b3, st->mem.swap_pct);
    gtk_label_set_text(GTK_LABEL(app->ov_ram_summary), buf);

    if (st->gpu.present) {
        snprintf(b1, sizeof(b1), "%.0f%%  |  %.1f C", st->gpu.busy_pct, st->gpu.temp_c);
        cw_ledbar_set(app->ov_gpu_bar, st->gpu.busy_pct, "Graphics (GPU)", b1);
    } else {
        cw_ledbar_set(app->ov_gpu_bar, 0.0, "Graphics (GPU)", "Not detected");
    }

    if (st->mount_count > 0) {
        cw_format_bytes(st->mounts[0].avail_bytes, b2, sizeof(b2));
        snprintf(b1, sizeof(b1), "%.0f%% full  (%s free)", st->mounts[0].used_pct, b2);
        cw_ledbar_set(app->ov_disk_bar, st->mounts[0].used_pct, "Main Disk (/)", b1);
    }

    if (st->battery.present) {
        snprintf(b1, sizeof(b1), "%d%%  (%s, %.1f W)", st->battery.capacity_pct, st->battery.status, st->battery.power_w);
        cw_ledbar_set(app->ov_bat_bar, (double)st->battery.capacity_pct, "Battery", b1);
    } else {
        cw_ledbar_set(app->ov_bat_bar, 100.0, "Power", "AC Desktop Power");
    }

    snprintf(buf, sizeof(buf),
             "Download: %.1f KiB/s   |   Upload: %.1f KiB/s\n"
             "VPN: %s   |   Proxy: %s",
             st->total_net_rx_kb_s, st->total_net_tx_kb_s,
             st->vpn_active ? st->vpn_names : "Not active",
             st->proxy_count > 0 ? "Configured" : "Direct (No proxy)");
    gtk_label_set_text(GTK_LABEL(app->ov_net_summary), buf);

    int active_disp = 0;
    for (int i = 0; i < st->display_count; i++) {
        if (strcmp(st->displays[i].status, "connected") == 0) active_disp++;
    }
    snprintf(buf, sizeof(buf),
             "OS: %s\nKernel: %s  (%s)\nSession: %s (%s)  |  Displays: %d active / %d ports  |  USB: %d",
             st->sys.os_name, st->sys.kernel, st->cpu.arch,
             st->sys.desktop_env, st->sys.session_type, active_disp, st->display_count, st->usb_count);
    gtk_label_set_text(GTK_LABEL(app->ov_sys_summary), buf);

    /* Tab 2: CPU */
    gtk_widget_queue_draw(app->cpu_scope->area);
    gtk_widget_queue_draw(app->cpu_grid->area);
    snprintf(buf, sizeof(buf), "%s (%s, %s)", st->cpu.model, st->cpu.vendor, st->cpu.arch);
    gtk_label_set_text(GTK_LABEL(app->cpu_model_lbl), buf);
    snprintf(buf, sizeof(buf),
             "Cores: %d physical / %d logical threads\n"
             "Clock Speed: %.0f MHz (Range: %.0f - %.0f MHz)\n"
             "Package Temperature: %.1f C",
             st->cpu.physical_cores, st->cpu.logical_cores,
             st->cpu.freq_cur_mhz, st->cpu.freq_min_mhz, st->cpu.freq_max_mhz, st->cpu.temp_c);
    gtk_label_set_text(GTK_LABEL(app->cpu_stats_lbl), buf);
    snprintf(buf, sizeof(buf),
             "Load Averages (1m / 5m / 15m): %.2f / %.2f / %.2f\n"
             "Running Tasks: %d active of %d total\n"
             "Context Switches: %llu /s   |   Interrupts: %llu /s",
             st->cpu.load_1m, st->cpu.load_5m, st->cpu.load_15m,
             st->cpu.procs_running, st->cpu.procs_total,
             (unsigned long long)st->cpu.ctxt_switches_sec,
             (unsigned long long)st->cpu.interrupts_sec);
    gtk_label_set_text(GTK_LABEL(app->cpu_expert_lbl), buf);

    /* Tab 3: Memory */
    gtk_widget_queue_draw(app->mem_scope->area);
    snprintf(b1, sizeof(b1), "%.1f%%", st->mem.used_pct);
    cw_donut_set(app->mem_donut, st->mem.used_pct, b1, "Active RAM");

    cw_format_bytes(st->mem.used_kb * 1024ULL, b1, sizeof(b1));
    cw_format_bytes(st->mem.total_kb * 1024ULL, b2, sizeof(b2));
    snprintf(buf, sizeof(buf), "%s / %s (%.1f%%)", b1, b2, st->mem.used_pct);
    cw_ledbar_set(app->mem_used_bar, st->mem.used_pct, "Active App Memory", buf);

    double cache_pct = st->mem.total_kb > 0 ? (100.0 * (double)(st->mem.cached_kb + st->mem.buffers_kb) / (double)st->mem.total_kb) : 0.0;
    cw_format_bytes((st->mem.cached_kb + st->mem.buffers_kb) * 1024ULL, b1, sizeof(b1));
    snprintf(buf, sizeof(buf), "%s (%.1f%% — instantly reclaimable)", b1, cache_pct);
    cw_ledbar_set(app->mem_cache_bar, cache_pct, "Linux File Cache & Buffers", buf);

    cw_format_bytes(st->mem.swap_used_kb * 1024ULL, b1, sizeof(b1));
    cw_format_bytes(st->mem.swap_total_kb * 1024ULL, b2, sizeof(b2));
    snprintf(buf, sizeof(buf), "%s / %s (%.1f%%)", b1, b2, st->mem.swap_pct);
    cw_ledbar_set(app->mem_swap_bar, st->mem.swap_pct, "Swap (Disk Overflow)", buf);

    cw_format_bytes(st->mem.available_kb * 1024ULL, b1, sizeof(b1));
    cw_format_bytes(st->mem.free_kb * 1024ULL, b2, sizeof(b2));
    cw_format_bytes(st->mem.dirty_kb * 1024ULL, b3, sizeof(b3));
    snprintf(buf, sizeof(buf), "Available for new apps: %s   |   Strictly Free: %s   |   Dirty Pages (pending write): %s",
             b1, b2, b3);
    gtk_label_set_text(GTK_LABEL(app->mem_details_lbl), buf);

    /* Tabs 4-8 */
    cw_update_tab_gpu(app);
    cw_update_tab_storage(app);
    cw_update_tab_network(app);
    cw_update_tab_power(app);
    cw_update_tab_peripherals(app);
}

cw_app_t *cw_app_create(void) {
    cw_app_t *app = calloc(1, sizeof(*app));
    app->interval_ms       = 1000;
    app->show_explanations = true;

    cw_state_init(&app->state);
    cw_state_sample(&app->state);

    app->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(app->window), "Computer Watch — Live Linux System Monitor");
    gtk_window_set_icon_name(GTK_WINDOW(app->window), "computer-watch");
    gtk_window_set_default_size(GTK_WINDOW(app->window), 1160, 760);
    gtk_style_context_add_class(gtk_widget_get_style_context(app->window), "cw-window");
    g_signal_connect(app->window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(app->window), vbox);

    /* Top Classic Utility Bar */
    GtkWidget *topbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(topbar), "cw-topbar");

    GtkWidget *title_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
    GtkWidget *t_lbl = gtk_label_new("COMPUTER WATCH");
    gtk_widget_set_halign(t_lbl, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(t_lbl), "cw-app-title");
    app->lbl_uptime = gtk_label_new("Initializing...");
    gtk_widget_set_halign(app->lbl_uptime, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(app->lbl_uptime), "cw-app-sub");
    gtk_box_pack_start(GTK_BOX(title_box), t_lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(title_box), app->lbl_uptime, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(topbar), title_box, TRUE, TRUE, 0);

    app->btn_explain = gtk_toggle_button_new_with_label("Guide: ON");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app->btn_explain), TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(app->btn_explain), "cw-toolbtn");
    g_signal_connect(app->btn_explain, "toggled", G_CALLBACK(on_explain_toggled), app);
    gtk_box_pack_start(GTK_BOX(topbar), app->btn_explain, FALSE, FALSE, 0);

    app->btn_pause = gtk_toggle_button_new_with_label("Pause");
    gtk_style_context_add_class(gtk_widget_get_style_context(app->btn_pause), "cw-toolbtn");
    g_signal_connect(app->btn_pause, "toggled", G_CALLBACK(on_pause_toggled), app);
    gtk_box_pack_start(GTK_BOX(topbar), app->btn_pause, FALSE, FALSE, 0);

    GtkWidget *btn_clear = gtk_button_new_with_label("Clear Graphs");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn_clear), "cw-toolbtn-subtle");
    g_signal_connect(btn_clear, "clicked", G_CALLBACK(on_clear_clicked), app);
    gtk_box_pack_start(GTK_BOX(topbar), btn_clear, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(vbox), topbar, FALSE, FALSE, 0);

    /* Main Tabbed Notebook */
    app->notebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(app->notebook), TRUE);

    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), build_tab_overview(app),     make_tab_label(CW_ICON_OVERVIEW,    "Overview"));
    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), build_tab_cpu(app),          make_tab_label(CW_ICON_CPU,         "Processor"));
    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), build_tab_mem(app),          make_tab_label(CW_ICON_RAM,         "Memory"));
    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), cw_build_tab_gpu(app),       make_tab_label(CW_ICON_GPU,         "Graphics & Screen"));
    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), cw_build_tab_storage(app),   make_tab_label(CW_ICON_STORAGE,     "Storage"));
    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), cw_build_tab_network(app),   make_tab_label(CW_ICON_NETWORK,     "Network & VPN"));
    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), cw_build_tab_power(app),     make_tab_label(CW_ICON_BATTERY,     "Power & Thermals"));
    gtk_notebook_append_page(GTK_NOTEBOOK(app->notebook), cw_build_tab_peripherals(app), make_tab_label(CW_ICON_PERIPHERALS, "Input & Devices"));

    gtk_box_pack_start(GTK_BOX(vbox), app->notebook, TRUE, TRUE, 0);

    /* Classic Status Bar Footer with Exact Required Attribution */
    GtkWidget *footer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(footer), "cw-footer");

    GtkWidget *credit = gtk_label_new("Computer Watch is a project by yunusemrevurgun.com, part of his Penguin Apps collection");
    gtk_widget_set_halign(credit, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(credit), "cw-footer-credit");
    gtk_box_pack_start(GTK_BOX(footer), credit, TRUE, TRUE, 0);

    app->lbl_footer_status = gtk_label_new("Read-Only Live Monitor");
    gtk_widget_set_halign(app->lbl_footer_status, GTK_ALIGN_END);
    gtk_style_context_add_class(gtk_widget_get_style_context(app->lbl_footer_status), "cw-footer-meta");
    gtk_box_pack_start(GTK_BOX(footer), app->lbl_footer_status, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(vbox), footer, FALSE, FALSE, 0);

    cw_app_refresh(app);
    app->timer_id = g_timeout_add(app->interval_ms, on_tick, app);
    return app;
}

void cw_app_destroy(cw_app_t *app) {
    if (!app) return;
    if (app->timer_id) g_source_remove(app->timer_id);
    free(app);
}
