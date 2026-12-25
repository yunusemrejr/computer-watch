#include "telemetry.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

static double monotonic_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void cw_ring_init(cw_ring_t *r) {
    memset(r, 0, sizeof(*r));
}

void cw_ring_clear(cw_ring_t *r) {
    memset(r, 0, sizeof(*r));
}

void cw_ring_push(cw_ring_t *r, double val) {
    if (isnan(val) || isinf(val)) val = 0.0;
    r->values[r->head] = val;
    r->head = (r->head + 1) % CW_HISTORY_LEN;
    if (r->count < CW_HISTORY_LEN) r->count++;

    double sum = 0.0, mx = 0.0;
    for (int i = 0; i < r->count; i++) {
        double v = cw_ring_get(r, i);
        sum += v;
        if (i == 0 || v > mx) mx = v;
    }
    r->peak = mx;
    r->avg  = (r->count > 0) ? (sum / (double)r->count) : 0.0;
}

double cw_ring_get(const cw_ring_t *r, int age_from_oldest) {
    if (r->count == 0 || age_from_oldest < 0 || age_from_oldest >= r->count)
        return 0.0;
    int start = (r->head - r->count + CW_HISTORY_LEN) % CW_HISTORY_LEN;
    int idx   = (start + age_from_oldest) % CW_HISTORY_LEN;
    return r->values[idx];
}

bool cw_read_file_str(const char *path, char *buf, size_t len) {
    if (!path || !buf || len == 0) return false;
    FILE *f = fopen(path, "r");
    if (!f) {
        buf[0] = '\0';
        return false;
    }
    size_t n = fread(buf, 1, len - 1, f);
    fclose(f);
    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' || buf[n - 1] == ' ' || buf[n - 1] == '\t')) {
        buf[--n] = '\0';
    }
    return n > 0;
}

bool cw_read_file_i64(const char *path, int64_t *out) {
    char buf[64];
    if (!cw_read_file_str(path, buf, sizeof(buf))) return false;
    char *end = NULL;
    long long v = strtoll(buf, &end, 10);
    if (end == buf) return false;
    *out = (int64_t)v;
    return true;
}

void cw_format_bytes(uint64_t bytes, char *buf, size_t len) {
    const char *units[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double v = (double)bytes;
    int u = 0;
    while (v >= 1024.0 && u < 4) {
        v /= 1024.0;
        u++;
    }
    if (u == 0)
        snprintf(buf, len, "%llu B", (unsigned long long)bytes);
    else if (v >= 100.0)
        snprintf(buf, len, "%.0f %s", v, units[u]);
    else if (v >= 10.0)
        snprintf(buf, len, "%.1f %s", v, units[u]);
    else
        snprintf(buf, len, "%.2f %s", v, units[u]);
}

void cw_format_uptime(uint64_t sec, char *buf, size_t len) {
    uint64_t days  = sec / 86400;
    uint64_t hours = (sec % 86400) / 3600;
    uint64_t mins  = (sec % 3600) / 60;
    uint64_t secs  = sec % 60;
    if (days > 0)
        snprintf(buf, len, "%llud %lluh %llum", (unsigned long long)days, (unsigned long long)hours, (unsigned long long)mins);
    else if (hours > 0)
        snprintf(buf, len, "%lluh %llum %llus", (unsigned long long)hours, (unsigned long long)mins, (unsigned long long)secs);
    else
        snprintf(buf, len, "%llum %llus", (unsigned long long)mins, (unsigned long long)secs);
}

static void collect_static_sysinfo(cw_state_t *st) {
    struct utsname u;
    if (uname(&u) == 0) {
        snprintf(st->sys.hostname, sizeof(st->sys.hostname), "%s", u.nodename);
        snprintf(st->sys.kernel, sizeof(st->sys.kernel), "%s %s", u.sysname, u.release);
        snprintf(st->cpu.arch, sizeof(st->cpu.arch), "%s", u.machine);
    }

    /* OS Pretty Name from /etc/os-release */
    snprintf(st->sys.os_name, sizeof(st->sys.os_name), "Linux");
    FILE *f = fopen("/etc/os-release", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "PRETTY_NAME=", 12) == 0) {
                char *p = line + 12;
                if (*p == '"') p++;
                char *e = strchr(p, '"');
                if (e) *e = '\0';
                else {
                    char *nl = strchr(p, '\n');
                    if (nl) *nl = '\0';
                }
                snprintf(st->sys.os_name, sizeof(st->sys.os_name), "%s", p);
                break;
            }
        }
        fclose(f);
    }

    const char *stype = getenv("XDG_SESSION_TYPE");
    snprintf(st->sys.session_type, sizeof(st->sys.session_type), "%s",
             (stype && *stype) ? stype : (getenv("WAYLAND_DISPLAY") ? "wayland" : "x11"));
    const char *de = getenv("XDG_CURRENT_DESKTOP");
    snprintf(st->sys.desktop_env, sizeof(st->sys.desktop_env), "%s",
             (de && *de) ? de : "Linux Desktop");

    /* CPU model / vendor / cores from /proc/cpuinfo */
    f = fopen("/proc/cpuinfo", "r");
    if (f) {
        char line[256];
        int logical = 0;
        int phys_cores = 0;
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "processor", 9) == 0) {
                logical++;
            } else if (strncmp(line, "model name", 10) == 0 && st->cpu.model[0] == '\0') {
                char *c = strchr(line, ':');
                if (c) {
                    c++;
                    while (*c == ' ' || *c == '\t') c++;
                    char *nl = strchr(c, '\n');
                    if (nl) *nl = '\0';
                    snprintf(st->cpu.model, sizeof(st->cpu.model), "%s", c);
                }
            } else if (strncmp(line, "vendor_id", 9) == 0 && st->cpu.vendor[0] == '\0') {
                char *c = strchr(line, ':');
                if (c) {
                    c++;
                    while (*c == ' ' || *c == '\t') c++;
                    char *nl = strchr(c, '\n');
                    if (nl) *nl = '\0';
                    snprintf(st->cpu.vendor, sizeof(st->cpu.vendor), "%s", c);
                }
            } else if (strncmp(line, "cpu cores", 9) == 0 && phys_cores == 0) {
                char *c = strchr(line, ':');
                if (c) phys_cores = atoi(c + 1);
            }
        }
        fclose(f);
        st->cpu.logical_cores  = logical > 0 ? logical : 1;
        st->cpu.physical_cores = phys_cores > 0 ? phys_cores : st->cpu.logical_cores;
    }

    int64_t fmin = 0, fmax = 0;
    if (cw_read_file_i64("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_min_freq", &fmin))
        st->cpu.freq_min_mhz = (double)fmin / 1000.0;
    if (cw_read_file_i64("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", &fmax))
        st->cpu.freq_max_mhz = (double)fmax / 1000.0;
}

static double calc_cpu_pct(const cw_cpu_raw_t *prev, const cw_cpu_raw_t *cur) {
    uint64_t prev_idle = prev->idle + prev->iowait;
    uint64_t cur_idle  = cur->idle + cur->iowait;
    uint64_t prev_non  = prev->user + prev->nice + prev->system + prev->irq + prev->softirq + prev->steal;
    uint64_t cur_non   = cur->user + cur->nice + cur->system + cur->irq + cur->softirq + cur->steal;
    uint64_t prev_tot  = prev_idle + prev_non;
    uint64_t cur_tot   = cur_idle + cur_non;
    if (cur_tot <= prev_tot) return 0.0;
    uint64_t d_tot  = cur_tot - prev_tot;
    uint64_t d_idle = (cur_idle >= prev_idle) ? (cur_idle - prev_idle) : 0;
    double pct = 100.0 * (double)(d_tot - d_idle) / (double)d_tot;
    if (pct < 0.0) pct = 0.0;
    if (pct > 100.0) pct = 100.0;
    return pct;
}

static void collect_cpu_and_sys(cw_state_t *st, double dt) {
    /* Uptime */
    FILE *f = fopen("/proc/uptime", "r");
    if (f) {
        double up = 0.0;
        if (fscanf(f, "%lf", &up) == 1) st->sys.uptime_sec = (uint64_t)up;
        fclose(f);
    }

    /* Loadavg */
    f = fopen("/proc/loadavg", "r");
    if (f) {
        int running = 0, total = 0;
        if (fscanf(f, "%lf %lf %lf %d/%d",
                   &st->cpu.load_1m, &st->cpu.load_5m, &st->cpu.load_15m,
                   &running, &total) >= 3) {
            st->cpu.procs_running = running;
            st->cpu.procs_total   = total;
        }
        fclose(f);
    }

    /* /proc/stat */
    f = fopen("/proc/stat", "r");
    if (f) {
        char line[512];
        uint64_t ctxt = 0, intr = 0;
        while (fgets(line, sizeof(line), f)) {
            if (strncmp(line, "cpu ", 4) == 0) {
                cw_cpu_raw_t cur = {0};
                sscanf(line + 4, "%llu %llu %llu %llu %llu %llu %llu %llu",
                       (unsigned long long *)&cur.user,
                       (unsigned long long *)&cur.nice,
                       (unsigned long long *)&cur.system,
                       (unsigned long long *)&cur.idle,
                       (unsigned long long *)&cur.iowait,
                       (unsigned long long *)&cur.irq,
                       (unsigned long long *)&cur.softirq,
                       (unsigned long long *)&cur.steal);
                if (st->cpu.has_prev) {
                    st->cpu.usage_pct = calc_cpu_pct(&st->cpu.prev_total, &cur);
                }
                st->cpu.prev_total = cur;
            } else if (strncmp(line, "cpu", 3) == 0 && isdigit((unsigned char)line[3])) {
                int idx = atoi(line + 3);
                if (idx >= 0 && idx < CW_MAX_CORES) {
                    cw_cpu_raw_t cur = {0};
                    const char *sp = strchr(line, ' ');
                    if (sp) {
                        sscanf(sp + 1, "%llu %llu %llu %llu %llu %llu %llu %llu",
                               (unsigned long long *)&cur.user,
                               (unsigned long long *)&cur.nice,
                               (unsigned long long *)&cur.system,
                               (unsigned long long *)&cur.idle,
                               (unsigned long long *)&cur.iowait,
                               (unsigned long long *)&cur.irq,
                               (unsigned long long *)&cur.softirq,
                               (unsigned long long *)&cur.steal);
                        if (st->cpu.has_prev) {
                            st->cpu.core_pct[idx] = calc_cpu_pct(&st->cpu.prev_cores[idx], &cur);
                        }
                        st->cpu.prev_cores[idx] = cur;
                    }
                }
            } else if (strncmp(line, "ctxt ", 5) == 0) {
                sscanf(line + 5, "%llu", (unsigned long long *)&ctxt);
            } else if (strncmp(line, "intr ", 5) == 0) {
                sscanf(line + 5, "%llu", (unsigned long long *)&intr);
            }
        }
        fclose(f);

        if (st->cpu.has_prev && dt > 0.05) {
            st->cpu.ctxt_switches_sec = (ctxt >= st->cpu.prev_ctxt) ? (uint64_t)((double)(ctxt - st->cpu.prev_ctxt) / dt) : 0;
            st->cpu.interrupts_sec    = (intr >= st->cpu.prev_intr) ? (uint64_t)((double)(intr - st->cpu.prev_intr) / dt) : 0;
        }
        st->cpu.prev_ctxt = ctxt;
        st->cpu.prev_intr = intr;
        st->cpu.has_prev  = true;
    }

    /* Average current CPU frequency across online cores */
    double fsum = 0.0;
    int fcnt = 0;
    int ncores = st->cpu.logical_cores;
    if (ncores > CW_MAX_CORES) ncores = CW_MAX_CORES;
    for (int i = 0; i < ncores; i++) {
        char path[128];
        int64_t khz = 0;
        snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", i);
        if (cw_read_file_i64(path, &khz) && khz > 0) {
            fsum += (double)khz / 1000.0;
            fcnt++;
        }
    }
    if (fcnt > 0) st->cpu.freq_cur_mhz = fsum / (double)fcnt;

    cw_ring_push(&st->cpu.history, st->cpu.usage_pct);
}

static void collect_mem(cw_state_t *st) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return;

    char line[256];
    uint64_t total = 0, avail = 0, free_kb = 0, buffers = 0, cached = 0, sreclaim = 0;
    uint64_t dirty = 0, swap_tot = 0, swap_free = 0;

    while (fgets(line, sizeof(line), f)) {
        uint64_t val = 0;
        if (sscanf(line, "MemTotal: %llu kB", (unsigned long long *)&val) == 1) total = val;
        else if (sscanf(line, "MemAvailable: %llu kB", (unsigned long long *)&val) == 1) avail = val;
        else if (sscanf(line, "MemFree: %llu kB", (unsigned long long *)&val) == 1) free_kb = val;
        else if (sscanf(line, "Buffers: %llu kB", (unsigned long long *)&val) == 1) buffers = val;
        else if (sscanf(line, "Cached: %llu kB", (unsigned long long *)&val) == 1) cached = val;
        else if (sscanf(line, "SReclaimable: %llu kB", (unsigned long long *)&val) == 1) sreclaim = val;
        else if (sscanf(line, "Dirty: %llu kB", (unsigned long long *)&val) == 1) dirty = val;
        else if (sscanf(line, "SwapTotal: %llu kB", (unsigned long long *)&val) == 1) swap_tot = val;
        else if (sscanf(line, "SwapFree: %llu kB", (unsigned long long *)&val) == 1) swap_free = val;
    }
    fclose(f);

    st->mem.total_kb      = total;
    st->mem.available_kb  = avail;
    st->mem.free_kb       = free_kb;
    st->mem.buffers_kb    = buffers;
    st->mem.cached_kb     = cached + sreclaim;
    st->mem.dirty_kb      = dirty;
    st->mem.used_kb       = (total >= avail) ? (total - avail) : 0;
    st->mem.swap_total_kb = swap_tot;
    st->mem.swap_free_kb  = swap_free;
    st->mem.swap_used_kb  = (swap_tot >= swap_free) ? (swap_tot - swap_free) : 0;

    st->mem.used_pct = (total > 0) ? (100.0 * (double)st->mem.used_kb / (double)total) : 0.0;
    st->mem.swap_pct = (swap_tot > 0) ? (100.0 * (double)st->mem.swap_used_kb / (double)swap_tot) : 0.0;

    cw_ring_push(&st->mem.history, st->mem.used_pct);
    cw_ring_push(&st->mem.swap_history, st->mem.swap_pct);
}

void cw_state_init(cw_state_t *st) {
    memset(st, 0, sizeof(*st));
    cw_ring_init(&st->cpu.history);
    cw_ring_init(&st->mem.history);
    cw_ring_init(&st->mem.swap_history);
    cw_ring_init(&st->gpu.history);
    cw_ring_init(&st->disk_read_history);
    cw_ring_init(&st->disk_write_history);
    cw_ring_init(&st->net_rx_history);
    cw_ring_init(&st->net_tx_history);
    collect_static_sysinfo(st);
    st->last_sample_time = monotonic_sec();
}

void cw_state_clear_history(cw_state_t *st) {
    cw_ring_clear(&st->cpu.history);
    cw_ring_clear(&st->mem.history);
    cw_ring_clear(&st->mem.swap_history);
    cw_ring_clear(&st->gpu.history);
    cw_ring_clear(&st->disk_read_history);
    cw_ring_clear(&st->disk_write_history);
    cw_ring_clear(&st->net_rx_history);
    cw_ring_clear(&st->net_tx_history);
}

void cw_state_sample(cw_state_t *st) {
    double now = monotonic_sec();
    double dt  = (st->sample_count > 0) ? (now - st->last_sample_time) : 1.0;
    if (dt < 0.05) dt = 0.05;
    st->last_sample_time = now;

    collect_cpu_and_sys(st, dt);
    collect_mem(st);
    cw_collect_hw(st, dt);
    cw_collect_net_and_peripherals(st, dt);
    st->sample_count++;
}

const char *cw_health_verdict(const cw_state_t *st, int *level_out) {
    /* 0 = healthy (green), 1 = busy/warm (amber), 2 = high/critical (red) */
    int lvl = 0;
    const char *msg = "System is running smoothly and comfortably.";

    if (st->cpu.temp_c >= 90.0 || st->mem.used_pct >= 92.0 || st->cpu.usage_pct >= 92.0) {
        lvl = 2;
        if (st->cpu.temp_c >= 90.0)
            msg = "High temperature detected — check airflow and heavy apps.";
        else if (st->mem.used_pct >= 92.0)
            msg = "Memory is nearly full — consider closing unused tabs or apps.";
        else
            msg = "Processor is working at full capacity right now.";
    } else if (st->cpu.temp_c >= 75.0 || st->mem.used_pct >= 78.0 || st->cpu.usage_pct >= 70.0) {
        lvl = 1;
        if (st->cpu.temp_c >= 75.0)
            msg = "System is running warm under active workload.";
        else if (st->mem.used_pct >= 78.0)
            msg = "Memory usage is elevated — still responsive.";
        else
            msg = "Processor is busy handling active tasks.";
    } else if (st->battery.present && !st->battery.ac_online && st->battery.capacity_pct <= 15) {
        lvl = 2;
        msg = "Battery is critically low — plug in power soon.";
    } else if (st->battery.present && !st->battery.ac_online && st->battery.capacity_pct <= 30) {
        lvl = 1;
        msg = "Running on battery — charge is getting low.";
    }

    if (level_out) *level_out = lvl;
    return msg;
}
