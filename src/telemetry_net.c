#include "telemetry.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static cw_net_kind_t classify_iface(const char *name) {
    if (strcmp(name, "lo") == 0) return CW_NET_LOOPBACK;
    if (strncmp(name, "tun", 3) == 0 || strncmp(name, "tap", 3) == 0 ||
        strncmp(name, "wg", 2) == 0 || strncmp(name, "tailscale", 9) == 0 ||
        strncmp(name, "ppp", 3) == 0 || strncmp(name, "proton", 6) == 0 ||
        strncmp(name, "nordlynx", 8) == 0 || strncmp(name, "mullvad", 7) == 0) {
        return CW_NET_VPN;
    }
    if (strncmp(name, "docker", 6) == 0 || strncmp(name, "br-", 3) == 0 ||
        strncmp(name, "virbr", 5) == 0 || strncmp(name, "lxcbr", 5) == 0 ||
        strncmp(name, "veth", 4) == 0) {
        return CW_NET_BRIDGE;
    }
    char wpath[128];
    struct stat sb;
    snprintf(wpath, sizeof(wpath), "/sys/class/net/%s/wireless", name);
    if (stat(wpath, &sb) == 0 || strncmp(name, "wl", 2) == 0) return CW_NET_WIFI;
    if (strncmp(name, "en", 2) == 0 || strncmp(name, "eth", 3) == 0) return CW_NET_ETHERNET;
    return CW_NET_UNKNOWN;
}

static cw_net_iface_t *find_or_add_iface(cw_state_t *st, const char *name) {
    for (int i = 0; i < st->iface_count; i++) {
        if (strcmp(st->ifaces[i].name, name) == 0) return &st->ifaces[i];
    }
    if (st->iface_count >= CW_MAX_NET_IFACES) return NULL;
    cw_net_iface_t *ni = &st->ifaces[st->iface_count++];
    memset(ni, 0, sizeof(*ni));
    snprintf(ni->name, sizeof(ni->name), "%s", name);
    ni->kind            = classify_iface(name);
    ni->wifi_signal_pct = -1;
    return ni;
}

static void collect_network(cw_state_t *st, double dt) {
    /* 1. Discover interfaces from /sys/class/net */
    DIR *dir = opendir("/sys/class/net");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != NULL) {
            if (ent->d_name[0] == '.') continue;
            cw_net_iface_t *ni = find_or_add_iface(st, ent->d_name);
            if (!ni) continue;

            char p[256], buf[64];
            snprintf(p, sizeof(p), "/sys/class/net/%s/operstate", ni->name);
            if (cw_read_file_str(p, buf, sizeof(buf))) {
                ni->is_up = (strcmp(buf, "up") == 0 || strcmp(buf, "unknown") == 0);
            }
            int64_t carrier = 0;
            snprintf(p, sizeof(p), "/sys/class/net/%s/carrier", ni->name);
            ni->has_carrier = (cw_read_file_i64(p, &carrier) && carrier == 1);

            snprintf(p, sizeof(p), "/sys/class/net/%s/address", ni->name);
            cw_read_file_str(p, ni->mac, sizeof(ni->mac));

            int64_t spd = 0;
            snprintf(p, sizeof(p), "/sys/class/net/%s/speed", ni->name);
            if (cw_read_file_i64(p, &spd) && spd > 0) ni->speed_mbps = (int)spd;
            else ni->speed_mbps = 0;

            int64_t rx = 0, tx = 0, rxe = 0, txe = 0;
            snprintf(p, sizeof(p), "/sys/class/net/%s/statistics/rx_bytes", ni->name);
            cw_read_file_i64(p, &rx);
            snprintf(p, sizeof(p), "/sys/class/net/%s/statistics/tx_bytes", ni->name);
            cw_read_file_i64(p, &tx);
            snprintf(p, sizeof(p), "/sys/class/net/%s/statistics/rx_errors", ni->name);
            cw_read_file_i64(p, &rxe);
            snprintf(p, sizeof(p), "/sys/class/net/%s/statistics/tx_errors", ni->name);
            cw_read_file_i64(p, &txe);

            ni->rx_bytes  = (uint64_t)(rx > 0 ? rx : 0);
            ni->tx_bytes  = (uint64_t)(tx > 0 ? tx : 0);
            ni->rx_errors = (uint64_t)(rxe > 0 ? rxe : 0);
            ni->tx_errors = (uint64_t)(txe > 0 ? txe : 0);

            if (ni->has_prev && dt > 0.05) {
                uint64_t drx = (ni->rx_bytes >= ni->prev_rx) ? (ni->rx_bytes - ni->prev_rx) : 0;
                uint64_t dtx = (ni->tx_bytes >= ni->prev_tx) ? (ni->tx_bytes - ni->prev_tx) : 0;
                ni->rx_kb_s  = ((double)drx / 1024.0) / dt;
                ni->tx_kb_s  = ((double)dtx / 1024.0) / dt;
            }
            ni->prev_rx  = ni->rx_bytes;
            ni->prev_tx  = ni->tx_bytes;
            ni->has_prev = true;
        }
        closedir(dir);
    }

    /* 2. IPv4 / IPv6 addresses via getifaddrs */
    for (int i = 0; i < st->iface_count; i++) {
        st->ifaces[i].ipv4[0] = '\0';
        st->ifaces[i].ipv6[0] = '\0';
    }
    struct ifaddrs *ifap = NULL;
    if (getifaddrs(&ifap) == 0) {
        for (struct ifaddrs *ifa = ifap; ifa != NULL; ifa = ifa->ifa_next) {
            if (!ifa->ifa_addr) continue;
            cw_net_iface_t *ni = find_or_add_iface(st, ifa->ifa_name);
            if (!ni) continue;
            if (ifa->ifa_flags & IFF_UP) ni->is_up = true;

            if (ifa->ifa_addr->sa_family == AF_INET && ni->ipv4[0] == '\0') {
                struct sockaddr_in *s4 = (struct sockaddr_in *)ifa->ifa_addr;
                inet_ntop(AF_INET, &s4->sin_addr, ni->ipv4, sizeof(ni->ipv4));
            } else if (ifa->ifa_addr->sa_family == AF_INET6 && ni->ipv6[0] == '\0') {
                struct sockaddr_in6 *s6 = (struct sockaddr_in6 *)ifa->ifa_addr;
                char tmp[64];
                if (inet_ntop(AF_INET6, &s6->sin6_addr, tmp, sizeof(tmp))) {
                    if (strncmp(tmp, "fe80:", 5) != 0)
                        snprintf(ni->ipv6, sizeof(ni->ipv6), "%s", tmp);
                }
            }
        }
        freeifaddrs(ifap);
    }

    /* 3. Wi-Fi signal strength from /proc/net/wireless */
    FILE *wf = fopen("/proc/net/wireless", "r");
    if (wf) {
        char line[256];
        int lno = 0;
        while (fgets(line, sizeof(line), wf)) {
            if (++lno <= 2) continue;
            char *colon = strchr(line, ':');
            if (!colon) continue;
            *colon = '\0';
            char *nm = line;
            while (*nm == ' ' || *nm == '\t') nm++;
            int status = 0;
            double qual = 0.0, level = 0.0;
            if (sscanf(colon + 1, "%d %lf %lf", &status, &qual, &level) >= 3) {
                cw_net_iface_t *ni = find_or_add_iface(st, nm);
                if (ni) {
                    int pct = (int)((qual / 70.0) * 100.0);
                    if (pct < 0) pct = 0;
                    if (pct > 100) pct = 100;
                    ni->wifi_signal_pct = pct;
                    ni->wifi_signal_dbm = (int)level;
                }
            }
        }
        fclose(wf);
    }

    /* 4. Aggregate external RX/TX (exclude loopback & virtual bridges to avoid double-counting) + VPN status */
    double tot_rx = 0.0, tot_tx = 0.0;
    st->vpn_active   = false;
    st->vpn_names[0] = '\0';
    for (int i = 0; i < st->iface_count; i++) {
        cw_net_iface_t *ni = &st->ifaces[i];
        if (ni->kind == CW_NET_WIFI || ni->kind == CW_NET_ETHERNET) {
            tot_rx += ni->rx_kb_s;
            tot_tx += ni->tx_kb_s;
        }
        if (ni->kind == CW_NET_VPN && ni->is_up && (ni->ipv4[0] != '\0' || ni->has_carrier)) {
            st->vpn_active = true;
            if (st->vpn_names[0] != '\0')
                strncat(st->vpn_names, ", ", sizeof(st->vpn_names) - strlen(st->vpn_names) - 1);
            strncat(st->vpn_names, ni->name, sizeof(st->vpn_names) - strlen(st->vpn_names) - 1);
        }
    }
    st->total_net_rx_kb_s = tot_rx;
    st->total_net_tx_kb_s = tot_tx;
    cw_ring_push(&st->net_rx_history, tot_rx);
    cw_ring_push(&st->net_tx_history, tot_tx);
}

static void collect_proxies(cw_state_t *st) {
    static const char *vars[] = {
        "http_proxy", "HTTP_PROXY",
        "https_proxy", "HTTPS_PROXY",
        "all_proxy", "ALL_PROXY",
        "no_proxy", "NO_PROXY"
    };
    st->proxy_count = 0;
    for (size_t i = 0; i < sizeof(vars) / sizeof(vars[0]) && st->proxy_count < CW_MAX_PROXIES; i++) {
        const char *v = getenv(vars[i]);
        if (v && *v) {
            cw_proxy_entry_t *pe = &st->proxies[st->proxy_count++];
            snprintf(pe->name, sizeof(pe->name), "%s", vars[i]);
            snprintf(pe->value, sizeof(pe->value), "%s", v);
        }
    }
}

static void collect_inputs(cw_state_t *st) {
    st->input_count = 0;
    FILE *f = fopen("/proc/bus/input/devices", "r");
    if (!f) return;

    char line[256];
    char cur_name[128] = {0};
    char cur_handlers[96] = {0};

    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "N: Name=", 8) == 0) {
            char *p = line + 8;
            if (*p == '"') p++;
            char *e = strchr(p, '"');
            if (e) *e = '\0';
            snprintf(cur_name, sizeof(cur_name), "%s", p);
        } else if (strncmp(line, "H: Handlers=", 12) == 0) {
            char *p = line + 12;
            char *nl = strchr(p, '\n');
            if (nl) *nl = '\0';
            snprintf(cur_handlers, sizeof(cur_handlers), "%s", p);
        } else if (line[0] == '\n' && cur_name[0] != '\0') {
            if (st->input_count < CW_MAX_INPUTS) {
                cw_input_dev_t *id = &st->inputs[st->input_count++];
                snprintf(id->name, sizeof(id->name), "%s", cur_name);
                snprintf(id->handlers, sizeof(id->handlers), "%s", cur_handlers);

                if (strstr(cur_name, "Touchpad") || strstr(cur_name, "TouchPad") || strstr(cur_name, "TrackPoint"))
                    id->kind = CW_INPUT_TOUCHPAD;
                else if (strstr(cur_name, "Mouse") || strstr(cur_name, "MOUSE") || strstr(cur_handlers, "mouse"))
                    id->kind = CW_INPUT_MOUSE;
                else if (strstr(cur_name, "Keyboard") || strstr(cur_name, "keyboard") ||
                         (strstr(cur_handlers, "kbd") && strstr(cur_handlers, "leds")))
                    id->kind = CW_INPUT_KEYBOARD;
                else if (strstr(cur_name, "Audio") || strstr(cur_name, "Headphone") || strstr(cur_name, "Mic"))
                    id->kind = CW_INPUT_AUDIO;
                else if (strstr(cur_name, "Button") || strstr(cur_name, "Lid") || strstr(cur_name, "Switch"))
                    id->kind = CW_INPUT_BUTTON;
                else
                    id->kind = CW_INPUT_OTHER;
            }
            cur_name[0]     = '\0';
            cur_handlers[0] = '\0';
        }
    }
    fclose(f);
}

static void collect_usb(cw_state_t *st) {
    st->usb_count = 0;
    DIR *dir = opendir("/sys/bus/usb/devices");
    if (!dir) return;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && st->usb_count < CW_MAX_USB) {
        if (ent->d_name[0] == '.' || strchr(ent->d_name, ':') != NULL) continue;

        char base[256], p[320], vid[16], pid[16];
        snprintf(base, sizeof(base), "/sys/bus/usb/devices/%s", ent->d_name);
        snprintf(p, sizeof(p), "%s/idVendor", base);
        if (!cw_read_file_str(p, vid, sizeof(vid))) continue;
        snprintf(p, sizeof(p), "%s/idProduct", base);
        if (!cw_read_file_str(p, pid, sizeof(pid))) continue;

        cw_usb_dev_t *u = &st->usbs[st->usb_count++];
        memset(u, 0, sizeof(*u));
        snprintf(u->bus_id, sizeof(u->bus_id), "%s", ent->d_name);
        snprintf(u->vendor_id, sizeof(u->vendor_id), "%s", vid);
        snprintf(u->product_id, sizeof(u->product_id), "%s", pid);

        snprintf(p, sizeof(p), "%s/manufacturer", base);
        if (!cw_read_file_str(p, u->manufacturer, sizeof(u->manufacturer)))
            snprintf(u->manufacturer, sizeof(u->manufacturer), "USB Vendor %s", vid);

        snprintf(p, sizeof(p), "%s/product", base);
        if (!cw_read_file_str(p, u->product, sizeof(u->product)))
            snprintf(u->product, sizeof(u->product), "USB Device %s:%s", vid, pid);

        snprintf(p, sizeof(p), "%s/speed", base);
        if (!cw_read_file_str(p, u->speed_mbps, sizeof(u->speed_mbps)))
            snprintf(u->speed_mbps, sizeof(u->speed_mbps), "?");
    }
    closedir(dir);
}

void cw_collect_net_and_peripherals(cw_state_t *st, double dt) {
    collect_network(st, dt);
    collect_proxies(st);
    /* Input & USB devices change rarely; refresh on first sample and every 5 samples */
    if (st->sample_count == 0 || (st->sample_count % 5) == 0) {
        collect_inputs(st);
        collect_usb(st);
    }
}
