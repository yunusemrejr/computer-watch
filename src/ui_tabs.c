#include "ui.h"

#include <stdio.h>
#include <string.h>

static GtkWidget *make_well_row(const char *left, const char *right) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "cw-well");
    GtkWidget *l = gtk_label_new(left);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "cw-kv-val");
    gtk_box_pack_start(GTK_BOX(row), l, TRUE, TRUE, 0);

    if (right && *right) {
        GtkWidget *r = gtk_label_new(right);
        gtk_label_set_xalign(GTK_LABEL(r), 1.0f);
        gtk_style_context_add_class(gtk_widget_get_style_context(r), "cw-kv-key");
        gtk_box_pack_start(GTK_BOX(row), r, FALSE, FALSE, 0);
    }
    return row;
}

/* ==================== Tab 4: Graphics & Screen ==================== */

GtkWidget *cw_build_tab_gpu(cw_app_t *app) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);

    gtk_box_pack_start(GTK_BOX(root),
        cw_make_explain(app,
            "Your Graphics Processor (GPU) draws everything on screen, accelerates video playback, and powers 3D apps. "
            "Below you can see live GPU load, video memory (VRAM), temperature, and all physical display connectors."),
        FALSE, FALSE, 0);

    GtkWidget *sc_body = NULL;
    GtkWidget *sc_card = cw_make_card("GPU Activity History", &sc_body);
    app->gpu_scope = cw_scope_new(&app->state.gpu.history, (cw_rgb_t){0.98, 0.44, 0.52}, "GPU Busy",
                                  NULL, (cw_rgb_t){0, 0, 0}, NULL, "%", 100.0, 155);
    gtk_box_pack_start(GTK_BOX(sc_body), app->gpu_scope->area, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), sc_card, FALSE, FALSE, 0);

    GtkWidget *g_body = NULL;
    GtkWidget *g_card = cw_make_card("Graphics Card Vitals", &g_body);
    app->gpu_busy_bar = cw_ledbar_new(true, (cw_rgb_t){0.92, 0.34, 0.44}, 32);
    app->gpu_vram_bar = cw_ledbar_new(false, (cw_rgb_t){0.42, 0.46, 0.88}, 32);
    gtk_box_pack_start(GTK_BOX(g_body), app->gpu_busy_bar->area, FALSE, FALSE, 2);
    gtk_box_pack_start(GTK_BOX(g_body), app->gpu_vram_bar->area, FALSE, FALSE, 2);
    app->gpu_details_lbl = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->gpu_details_lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(g_body), app->gpu_details_lbl, FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(root), g_card, FALSE, FALSE, 0);

    GtkWidget *d_body = NULL;
    GtkWidget *d_card = cw_make_card("Display Connectors & Screen Details", &d_body);
    app->disp_list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_box_pack_start(GTK_BOX(d_body), app->disp_list_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), d_card, FALSE, FALSE, 0);

    return cw_make_scrolled(root);
}

void cw_update_tab_gpu(cw_app_t *app) {
    const cw_state_t *st = &app->state;
    char buf[384], b1[48], b2[48];

    gtk_widget_queue_draw(app->gpu_scope->area);
    if (st->gpu.present) {
        snprintf(buf, sizeof(buf), "%.0f%%", st->gpu.busy_pct);
        cw_ledbar_set(app->gpu_busy_bar, st->gpu.busy_pct, "GPU Engine Load", st->gpu.has_busy ? buf : "N/A");

        if (st->gpu.has_vram && st->gpu.vram_total_bytes > 0) {
            double vpct = 100.0 * (double)st->gpu.vram_used_bytes / (double)st->gpu.vram_total_bytes;
            cw_format_bytes(st->gpu.vram_used_bytes, b1, sizeof(b1));
            cw_format_bytes(st->gpu.vram_total_bytes, b2, sizeof(b2));
            snprintf(buf, sizeof(buf), "%s / %s (%.0f%%)", b1, b2, vpct);
            cw_ledbar_set(app->gpu_vram_bar, vpct, "Video Memory (VRAM)", buf);
        } else {
            cw_ledbar_set(app->gpu_vram_bar, 0.0, "Video Memory (VRAM)", "Shared System RAM");
        }

        snprintf(buf, sizeof(buf), "Model: %s   |   Driver: %s   |   Temp: %.1f C   |   Power: %.1f W",
                 st->gpu.name, st->gpu.driver,
                 st->gpu.has_temp ? st->gpu.temp_c : 0.0,
                 st->gpu.has_power ? st->gpu.power_w : 0.0);
        gtk_label_set_text(GTK_LABEL(app->gpu_details_lbl), buf);
    } else {
        cw_ledbar_set(app->gpu_busy_bar, 0.0, "GPU Engine Load", "Not detected");
        cw_ledbar_set(app->gpu_vram_bar, 0.0, "Video Memory (VRAM)", "Not detected");
        gtk_label_set_text(GTK_LABEL(app->gpu_details_lbl), "No DRM graphics adapter exposed in /sys/class/drm.");
    }

    cw_clear_container(app->disp_list_box);
    for (int i = 0; i < st->display_count; i++) {
        const cw_display_t *d = &st->displays[i];
        if (strcmp(d->status, "connected") == 0) {
            snprintf(buf, sizeof(buf), "CONNECTED  |  %dx%d", d->width, d->height);
        } else {
            snprintf(buf, sizeof(buf), "Disconnected (empty port)");
        }
        gtk_box_pack_start(GTK_BOX(app->disp_list_box), make_well_row(d->name, buf), FALSE, FALSE, 0);
    }
    gtk_widget_show_all(app->disp_list_box);
}

/* ==================== Tab 5: Storage (SSD & HDD) ==================== */

GtkWidget *cw_build_tab_storage(cw_app_t *app) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);

    gtk_box_pack_start(GTK_BOX(root),
        cw_make_explain(app,
            "Storage holds your files, apps, and operating system. SSDs (NVMe/Flash) are fast with no moving parts; "
            "HDDs use spinning platters. Watch live read/write speed above and free space per drive below."),
        FALSE, FALSE, 0);

    GtkWidget *sc_body = NULL;
    GtkWidget *sc_card = cw_make_card("Live Disk Read / Write Speed (MB/s)", &sc_body);
    app->disk_scope = cw_scope_new(&app->state.disk_read_history, (cw_rgb_t){0.52, 0.80, 0.09}, "Read",
                                   &app->state.disk_write_history, (cw_rgb_t){0.98, 0.75, 0.14}, "Write",
                                   "MB/s", 0.0, 150);
    gtk_box_pack_start(GTK_BOX(sc_body), app->disk_scope->area, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), sc_card, FALSE, FALSE, 0);

    GtkWidget *hw_body = NULL;
    GtkWidget *hw_card = cw_make_card("Physical Drives (SSD / HDD)", &hw_body);
    app->disk_hw_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_box_pack_start(GTK_BOX(hw_body), app->disk_hw_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), hw_card, FALSE, FALSE, 0);

    GtkWidget *m_body = NULL;
    GtkWidget *m_card = cw_make_card("Mounted Partitions & Free Space", &m_body);
    app->disk_mounts_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start(GTK_BOX(m_body), app->disk_mounts_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), m_card, FALSE, FALSE, 0);

    return cw_make_scrolled(root);
}

void cw_update_tab_storage(cw_app_t *app) {
    const cw_state_t *st = &app->state;
    char left[160], right[160], sz[48], av[48];

    gtk_widget_queue_draw(app->disk_scope->area);

    cw_clear_container(app->disk_hw_box);
    for (int i = 0; i < st->disk_count; i++) {
        const cw_disk_t *d = &st->disks[i];
        cw_format_bytes(d->size_bytes, sz, sizeof(sz));
        snprintf(left, sizeof(left), "[%s] /dev/%s — %s", d->is_ssd ? "SSD" : "HDD", d->name, d->model);
        snprintf(right, sizeof(right), "Size: %s  |  R: %.1f MB/s  W: %.1f MB/s", sz, d->read_mb_s, d->write_mb_s);
        gtk_box_pack_start(GTK_BOX(app->disk_hw_box), make_well_row(left, right), FALSE, FALSE, 0);
    }
    gtk_widget_show_all(app->disk_hw_box);

    cw_clear_container(app->disk_mounts_box);
    for (int i = 0; i < st->mount_count; i++) {
        const cw_mount_t *m = &st->mounts[i];
        cw_format_bytes(m->total_bytes, sz, sizeof(sz));
        cw_format_bytes(m->avail_bytes, av, sizeof(av));
        snprintf(left, sizeof(left), "%s  (%s, %s)", m->mountpoint, m->fstype, m->device);
        snprintf(right, sizeof(right), "%.1f%% used  |  %s free of %s", m->used_pct, av, sz);
        cw_ledbar_t *bar = cw_ledbar_new(true, (cw_rgb_t){0.45, 0.68, 0.16}, 32);
        cw_ledbar_set(bar, m->used_pct, left, right);
        gtk_box_pack_start(GTK_BOX(app->disk_mounts_box), bar->area, FALSE, FALSE, 0);
    }
    gtk_widget_show_all(app->disk_mounts_box);
}

/* ==================== Tab 6: Network, Wi-Fi & VPN ==================== */

static const char *net_kind_name(cw_net_kind_t k) {
    switch (k) {
        case CW_NET_WIFI:     return "Wi-Fi";
        case CW_NET_ETHERNET: return "Ethernet";
        case CW_NET_VPN:      return "VPN Tunnel";
        case CW_NET_BRIDGE:   return "Virtual Bridge";
        case CW_NET_LOOPBACK: return "Loopback";
        default:              return "Interface";
    }
}

GtkWidget *cw_build_tab_network(cw_app_t *app) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);

    gtk_box_pack_start(GTK_BOX(root),
        cw_make_explain(app,
            "Network monitors your Wi-Fi, Ethernet cable, VPN tunnels, and Proxy settings in real time. "
            "Download (RX) is data coming into your computer; Upload (TX) is data going out."),
        FALSE, FALSE, 0);

    app->net_vpn_banner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(app->net_vpn_banner), "cw-status-ok");
    app->net_vpn_lbl = gtk_label_new("Checking VPN & Proxy status...");
    gtk_label_set_xalign(GTK_LABEL(app->net_vpn_lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(app->net_vpn_banner), app->net_vpn_lbl, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(root), app->net_vpn_banner, FALSE, FALSE, 0);

    GtkWidget *sc_body = NULL;
    GtkWidget *sc_card = cw_make_card("Live Internet Traffic (KiB/s)", &sc_body);
    app->net_scope = cw_scope_new(&app->state.net_rx_history, (cw_rgb_t){0.22, 0.74, 0.97}, "Download",
                                  &app->state.net_tx_history, (cw_rgb_t){0.91, 0.47, 0.98}, "Upload",
                                  "KiB/s", 0.0, 150);
    gtk_box_pack_start(GTK_BOX(sc_body), app->net_scope->area, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), sc_card, FALSE, FALSE, 0);

    GtkWidget *p_body = NULL;
    GtkWidget *p_card = cw_make_card("Proxy Configuration (Environment)", &p_body);
    app->net_proxy_lbl = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->net_proxy_lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(p_body), app->net_proxy_lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), p_card, FALSE, FALSE, 0);

    GtkWidget *i_body = NULL;
    GtkWidget *i_card = cw_make_card("Network Cards & Interfaces", &i_body);
    app->net_ifaces_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_box_pack_start(GTK_BOX(i_body), app->net_ifaces_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), i_card, FALSE, FALSE, 0);

    return cw_make_scrolled(root);
}

void cw_update_tab_network(cw_app_t *app) {
    const cw_state_t *st = &app->state;
    char left[160], right[220];

    gtk_widget_queue_draw(app->net_scope->area);

    if (st->vpn_active) {
        snprintf(right, sizeof(right), "VPN ACTIVE: %s  (Encrypted tunnel interface is up)", st->vpn_names);
    } else {
        snprintf(right, sizeof(right), "VPN: No active VPN tunnel interface detected");
    }
    gtk_label_set_text(GTK_LABEL(app->net_vpn_lbl), right);

    if (st->proxy_count == 0) {
        gtk_label_set_text(GTK_LABEL(app->net_proxy_lbl), "Direct connection — no HTTP/HTTPS/ALL proxy environment variables set.");
    } else {
        char pbuf[512] = {0};
        for (int i = 0; i < st->proxy_count; i++) {
            char line[240];
            snprintf(line, sizeof(line), "%s = %s%s", st->proxies[i].name, st->proxies[i].value,
                     (i + 1 < st->proxy_count) ? "\n" : "");
            strncat(pbuf, line, sizeof(pbuf) - strlen(pbuf) - 1);
        }
        gtk_label_set_text(GTK_LABEL(app->net_proxy_lbl), pbuf);
    }

    cw_clear_container(app->net_ifaces_box);
    /* Sort interfaces: Wi-Fi, Ethernet, VPN, Other, Virtual Bridge; active/IP first */
    int order[CW_MAX_NET_IFACES];
    int count = 0;
    for (int i = 0; i < st->iface_count; i++) {
        if (st->ifaces[i].kind != CW_NET_LOOPBACK) order[count++] = i;
    }
    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            const cw_net_iface_t *a = &st->ifaces[order[i]];
            const cw_net_iface_t *b = &st->ifaces[order[j]];
            int pa = (a->kind == CW_NET_WIFI) ? 0 : (a->kind == CW_NET_ETHERNET) ? 1 : (a->kind == CW_NET_VPN) ? 2 : (a->kind == CW_NET_BRIDGE) ? 4 : 3;
            int pb = (b->kind == CW_NET_WIFI) ? 0 : (b->kind == CW_NET_ETHERNET) ? 1 : (b->kind == CW_NET_VPN) ? 2 : (b->kind == CW_NET_BRIDGE) ? 4 : 3;
            int aa = (a->ipv4[0] != '\0' || a->rx_kb_s > 0.01) ? 0 : 1;
            int ab = (b->ipv4[0] != '\0' || b->rx_kb_s > 0.01) ? 0 : 1;
            if (pa > pb || (pa == pb && aa > ab)) {
                int tmp = order[i]; order[i] = order[j]; order[j] = tmp;
            }
        }
    }
    GtkWidget *ngrid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(ngrid), 8);
    gtk_grid_set_row_spacing(GTK_GRID(ngrid), 5);
    gtk_grid_set_column_homogeneous(GTK_GRID(ngrid), TRUE);
    for (int k = 0; k < count; k++) {
        const cw_net_iface_t *ni = &st->ifaces[order[k]];
        snprintf(left, sizeof(left), "[%s] %s (%s)", net_kind_name(ni->kind), ni->name,
                 ni->is_up ? "UP" : "DOWN");

        char sig[48] = "";
        if (ni->wifi_signal_pct >= 0)
            snprintf(sig, sizeof(sig), " | %d%% (%ddBm)", ni->wifi_signal_pct, ni->wifi_signal_dbm);
        else if (ni->speed_mbps > 0)
            snprintf(sig, sizeof(sig), " | %dMbps", ni->speed_mbps);

        const char *ip_show = ni->ipv4[0] ? ni->ipv4 : (ni->ipv6[0] ? ni->ipv6 : "no IP");
        snprintf(right, sizeof(right), "%s%s | R:%.0f T:%.0f",
                 ip_show, sig, ni->rx_kb_s, ni->tx_kb_s);
        gtk_grid_attach(GTK_GRID(ngrid), make_well_row(left, right), k % 2, k / 2, 1, 1);
    }
    gtk_box_pack_start(GTK_BOX(app->net_ifaces_box), ngrid, FALSE, FALSE, 0);
    gtk_widget_show_all(app->net_ifaces_box);
}

/* ==================== Tab 7: Power & Thermals ==================== */

GtkWidget *cw_build_tab_power(cw_app_t *app) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);

    gtk_box_pack_start(GTK_BOX(root),
        cw_make_explain(app,
            "Power & Thermals tracks your battery charge, wear/health, power draw in Watts, cooling fans, "
            "and every temperature sensor on your motherboard, CPU, GPU, and NVMe drives."),
        FALSE, FALSE, 0);

    GtkWidget *top = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(top), 10);

    GtkWidget *b1 = NULL, *b2 = NULL;
    GtkWidget *c1 = cw_make_card("Battery Charge", &b1);
    app->bat_donut = cw_donut_new((cw_rgb_t){0.14, 0.66, 0.36}, 135);
    gtk_widget_set_halign(app->bat_donut->area, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(b1), app->bat_donut->area, TRUE, TRUE, 0);
    gtk_grid_attach(GTK_GRID(top), c1, 0, 0, 1, 1);

    GtkWidget *c2 = cw_make_card("Battery Health & Power Draw", &b2);
    gtk_widget_set_hexpand(c2, TRUE);
    app->bat_health_bar = cw_ledbar_new(false, (cw_rgb_t){0.14, 0.62, 0.42}, 32);
    gtk_box_pack_start(GTK_BOX(b2), app->bat_health_bar->area, FALSE, FALSE, 4);
    app->bat_details_lbl = gtk_label_new("...");
    gtk_label_set_xalign(GTK_LABEL(app->bat_details_lbl), 0.0f);
    gtk_box_pack_start(GTK_BOX(b2), app->bat_details_lbl, FALSE, FALSE, 4);
    gtk_grid_attach(GTK_GRID(top), c2, 1, 0, 2, 1);
    gtk_box_pack_start(GTK_BOX(root), top, FALSE, FALSE, 0);

    GtkWidget *t_body = NULL;
    GtkWidget *t_card = cw_make_card("Temperature Sensors (Hardware Monitor)", &t_body);
    app->thermals_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_box_pack_start(GTK_BOX(t_body), app->thermals_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), t_card, FALSE, FALSE, 0);

    GtkWidget *f_body = NULL;
    GtkWidget *f_card = cw_make_card("Cooling Fans", &f_body);
    app->fans_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_box_pack_start(GTK_BOX(f_body), app->fans_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), f_card, FALSE, FALSE, 0);

    return cw_make_scrolled(root);
}

void cw_update_tab_power(cw_app_t *app) {
    const cw_state_t *st = &app->state;
    char buf[256], b1[64], b2[64];

    if (st->battery.present) {
        snprintf(b1, sizeof(b1), "%d%%", st->battery.capacity_pct);
        cw_donut_set(app->bat_donut, (double)st->battery.capacity_pct, b1, st->battery.status);

        snprintf(b2, sizeof(b2), "%.1f%% of original factory capacity", st->battery.health_pct);
        cw_ledbar_set(app->bat_health_bar, st->battery.health_pct, "Battery Health", b2);

        snprintf(buf, sizeof(buf),
                 "AC Adapter: %s   |   Power Draw: %.2f W   |   Voltage: %.2f V\n"
                 "Charge Cycles: %d   |   Battery Device: %s",
                 st->battery.ac_online ? "Plugged In" : "On Battery",
                 st->battery.power_w, st->battery.voltage_v,
                 st->battery.cycle_count, st->battery.name);
        gtk_label_set_text(GTK_LABEL(app->bat_details_lbl), buf);
    } else {
        cw_donut_set(app->bat_donut, 100.0, "AC", "Desktop");
        cw_ledbar_set(app->bat_health_bar, 100.0, "Battery Health", "No battery installed");
        gtk_label_set_text(GTK_LABEL(app->bat_details_lbl), "Running on direct AC mains power.");
    }

    cw_clear_container(app->thermals_box);
    GtkWidget *tgrid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(tgrid), 12);
    gtk_grid_set_row_spacing(GTK_GRID(tgrid), 6);
    gtk_grid_set_column_homogeneous(GTK_GRID(tgrid), TRUE);
    for (int i = 0; i < st->thermal_count && i < 12; i++) {
        const cw_thermal_t *t = &st->thermals[i];
        snprintf(b1, sizeof(b1), "%s (%s)", t->label, t->source);
        snprintf(b2, sizeof(b2), "%.1f C", t->temp_c);
        cw_ledbar_t *bar = cw_ledbar_new(true, (cw_rgb_t){0.9, 0.4, 0.2}, 28);
        cw_ledbar_set(bar, t->temp_c, b1, b2);
        gtk_grid_attach(GTK_GRID(tgrid), bar->area, i % 2, i / 2, 1, 1);
    }
    gtk_box_pack_start(GTK_BOX(app->thermals_box), tgrid, FALSE, FALSE, 0);
    gtk_widget_show_all(app->thermals_box);

    cw_clear_container(app->fans_box);
    if (st->fan_count == 0) {
        gtk_box_pack_start(GTK_BOX(app->fans_box), make_well_row("No fan RPM sensors exposed", "Passive or firmware-controlled"), FALSE, FALSE, 0);
    } else {
        for (int i = 0; i < st->fan_count; i++) {
            snprintf(b1, sizeof(b1), "%s (%s)", st->fans[i].label, st->fans[i].source);
            snprintf(b2, sizeof(b2), "%d RPM", st->fans[i].rpm);
            gtk_box_pack_start(GTK_BOX(app->fans_box), make_well_row(b1, b2), FALSE, FALSE, 0);
        }
    }
    gtk_widget_show_all(app->fans_box);
}

/* ==================== Tab 8: Input & Peripherals ==================== */

static const char *input_kind_label(cw_input_kind_t k) {
    switch (k) {
        case CW_INPUT_KEYBOARD: return "Keyboard";
        case CW_INPUT_TOUCHPAD: return "Touchpad / TrackPoint";
        case CW_INPUT_MOUSE:    return "Mouse";
        case CW_INPUT_AUDIO:    return "Audio";
        case CW_INPUT_BUTTON:   return "System Button";
        default:                return "Input Device";
    }
}

GtkWidget *cw_build_tab_peripherals(cw_app_t *app) {
    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 10);

    gtk_box_pack_start(GTK_BOX(root),
        cw_make_explain(app,
            "Input & Devices lists your keyboard, touchpad, mice, and every plugged-in USB peripheral "
            "(cameras, fingerprint readers, Bluetooth radios, external mice) directly from the Linux kernel."),
        FALSE, FALSE, 0);

    GtkWidget *in_body = NULL;
    GtkWidget *in_card = cw_make_card("Keyboards, Touchpads, Mice & Input Devices", &in_body);
    app->inputs_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_pack_start(GTK_BOX(in_body), app->inputs_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), in_card, FALSE, FALSE, 0);

    GtkWidget *u_body = NULL;
    GtkWidget *u_card = cw_make_card("Connected USB Peripherals", &u_body);
    app->usb_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_pack_start(GTK_BOX(u_body), app->usb_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), u_card, FALSE, FALSE, 0);

    return cw_make_scrolled(root);
}

void cw_update_tab_peripherals(cw_app_t *app) {
    const cw_state_t *st = &app->state;
    char left[192], right[160];

    /* Only rebuild input/USB lists when refreshed (every 5 samples or first sample) */
    if (st->sample_count > 1 && (st->sample_count % 5) != 1) return;

    cw_clear_container(app->inputs_box);
    for (int i = 0; i < st->input_count; i++) {
        const cw_input_dev_t *id = &st->inputs[i];
        snprintf(left, sizeof(left), "[%s] %s", input_kind_label(id->kind), id->name);
        snprintf(right, sizeof(right), "Handlers: %s", id->handlers);
        gtk_box_pack_start(GTK_BOX(app->inputs_box), make_well_row(left, right), FALSE, FALSE, 0);
    }
    gtk_widget_show_all(app->inputs_box);

    cw_clear_container(app->usb_box);
    for (int i = 0; i < st->usb_count; i++) {
        const cw_usb_dev_t *u = &st->usbs[i];
        snprintf(left, sizeof(left), "%s — %s", u->manufacturer, u->product);
        snprintf(right, sizeof(right), "ID %s:%s  |  %s Mbps  |  Port %s",
                 u->vendor_id, u->product_id, u->speed_mbps, u->bus_id);
        gtk_box_pack_start(GTK_BOX(app->usb_box), make_well_row(left, right), FALSE, FALSE, 0);
    }
    gtk_widget_show_all(app->usb_box);
}
