#include "telemetry.h"

#include <ctype.h>
#include <dirent.h>
#include <mntent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>
#include <unistd.h>

static void collect_hwmon(cw_state_t *st) {
    st->thermal_count = 0;
    st->fan_count     = 0;

    DIR *dir = opendir("/sys/class/hwmon");
    if (!dir) return;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, "hwmon", 5) != 0) continue;

        char base[256], name[64];
        snprintf(base, sizeof(base), "/sys/class/hwmon/%s", ent->d_name);
        char name_path[300];
        snprintf(name_path, sizeof(name_path), "%s/name", base);
        if (!cw_read_file_str(name_path, name, sizeof(name))) {
            snprintf(name, sizeof(name), "%s", ent->d_name);
        }

        /* Temperatures: temp1_input .. temp12_input */
        for (int i = 1; i <= 12 && st->thermal_count < CW_MAX_THERMALS; i++) {
            char p_in[320], p_lbl[320], p_crit[320];
            snprintf(p_in, sizeof(p_in), "%s/temp%d_input", base, i);
            int64_t mdeg = 0;
            if (!cw_read_file_i64(p_in, &mdeg)) continue;
            if (mdeg <= 0 || mdeg > 150000) continue;

            cw_thermal_t *t = &st->thermals[st->thermal_count++];
            memset(t, 0, sizeof(*t));
            snprintf(t->source, sizeof(t->source), "%s/%s", name, ent->d_name);
            snprintf(p_lbl, sizeof(p_lbl), "%s/temp%d_label", base, i);
            if (!cw_read_file_str(p_lbl, t->label, sizeof(t->label))) {
                snprintf(t->label, sizeof(t->label), "%s #%d", name, i);
            }
            t->temp_c = (double)mdeg / 1000.0;

            int64_t crit = 0;
            snprintf(p_crit, sizeof(p_crit), "%s/temp%d_crit", base, i);
            if (cw_read_file_i64(p_crit, &crit) && crit > 0) {
                t->crit_c = (double)crit / 1000.0;
            }

            /* Feed CPU temp from k10temp / coretemp / zenpower / acpitz */
            if (strcmp(name, "k10temp") == 0 || strcmp(name, "coretemp") == 0 ||
                strcmp(name, "zenpower") == 0) {
                if (st->cpu.temp_c == 0.0 || strstr(t->label, "Tctl") || strstr(t->label, "Package")) {
                    st->cpu.temp_c = t->temp_c;
                }
            } else if (strcmp(name, "acpitz") == 0 && st->cpu.temp_c == 0.0) {
                st->cpu.temp_c = t->temp_c;
            }

            /* Feed GPU temp from amdgpu / nouveau / i915 */
            if (strcmp(name, "amdgpu") == 0 || strcmp(name, "nouveau") == 0) {
                if (!st->gpu.has_temp || strstr(t->label, "edge")) {
                    st->gpu.temp_c   = t->temp_c;
                    st->gpu.has_temp = true;
                }
            }
        }

        /* GPU power from amdgpu hwmon */
        if (strcmp(name, "amdgpu") == 0) {
            char p_pwr[320];
            int64_t uw = 0;
            snprintf(p_pwr, sizeof(p_pwr), "%s/power1_average", base);
            if (!cw_read_file_i64(p_pwr, &uw)) {
                snprintf(p_pwr, sizeof(p_pwr), "%s/power1_input", base);
                cw_read_file_i64(p_pwr, &uw);
            }
            if (uw > 0) {
                st->gpu.power_w   = (double)uw / 1000000.0;
                st->gpu.has_power = true;
            }
        }

        /* Fans: fan1_input .. fan6_input */
        for (int i = 1; i <= 6 && st->fan_count < CW_MAX_FANS; i++) {
            char p_in[320], p_lbl[320];
            snprintf(p_in, sizeof(p_in), "%s/fan%d_input", base, i);
            int64_t rpm = 0;
            if (!cw_read_file_i64(p_in, &rpm)) continue;

            cw_fan_t *fn = &st->fans[st->fan_count++];
            memset(fn, 0, sizeof(*fn));
            snprintf(fn->source, sizeof(fn->source), "%s", name);
            snprintf(p_lbl, sizeof(p_lbl), "%s/fan%d_label", base, i);
            if (!cw_read_file_str(p_lbl, fn->label, sizeof(fn->label))) {
                snprintf(fn->label, sizeof(fn->label), "%s Fan %d", name, i);
            }
            fn->rpm = (int)rpm;
        }
    }
    closedir(dir);
}

static void collect_gpu_and_drm(cw_state_t *st) {
    DIR *dir = opendir("/sys/class/drm");
    if (!dir) return;

    int disp_cnt = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (strncmp(ent->d_name, "card", 4) != 0) continue;

        /* Connector like card1-eDP-1, card1-HDMI-A-1 */
        const char *dash = strchr(ent->d_name, '-');
        if (dash && disp_cnt < CW_MAX_DISPLAYS) {
            char p_stat[300], status[32];
            snprintf(p_stat, sizeof(p_stat), "/sys/class/drm/%s/status", ent->d_name);
            if (cw_read_file_str(p_stat, status, sizeof(status))) {
                cw_display_t *d = &st->displays[disp_cnt++];
                memset(d, 0, sizeof(*d));
                snprintf(d->name, sizeof(d->name), "%s", dash + 1);
                snprintf(d->status, sizeof(d->status), "%s", status);

                if (strcmp(status, "connected") == 0) {
                    char p_modes[300], mode[64];
                    snprintf(p_modes, sizeof(p_modes), "/sys/class/drm/%s/modes", ent->d_name);
                    FILE *mf = fopen(p_modes, "r");
                    if (mf) {
                        if (fgets(mode, sizeof(mode), mf)) {
                            int w = 0, h = 0;
                            if (sscanf(mode, "%dx%d", &w, &h) == 2) {
                                d->width  = w;
                                d->height = h;
                            }
                        }
                        fclose(mf);
                    }
                }
            }
            continue;
        }

        /* Primary GPU card (card0 / card1) */
        if (!dash && !st->gpu.present) {
            char dev_base[300];
            snprintf(dev_base, sizeof(dev_base), "/sys/class/drm/%s/device", ent->d_name);

            char uevent[320];
            snprintf(uevent, sizeof(uevent), "%s/uevent", dev_base);
            FILE *uf = fopen(uevent, "r");
            if (uf) {
                st->gpu.present = true;
                char line[256];
                while (fgets(line, sizeof(line), uf)) {
                    char *nl = strchr(line, '\n');
                    if (nl) *nl = '\0';
                    if (strncmp(line, "DRIVER=", 7) == 0)
                        snprintf(st->gpu.driver, sizeof(st->gpu.driver), "%s", line + 7);
                    else if (strncmp(line, "PCI_SLOT_NAME=", 14) == 0)
                        snprintf(st->gpu.pci_slot, sizeof(st->gpu.pci_slot), "%s", line + 14);
                }
                fclose(uf);

                if (st->gpu.name[0] == '\0') {
                    if (strcmp(st->gpu.driver, "amdgpu") == 0)
                        snprintf(st->gpu.name, sizeof(st->gpu.name), "AMD Radeon Graphics (%s)", st->gpu.pci_slot);
                    else if (strcmp(st->gpu.driver, "i915") == 0 || strcmp(st->gpu.driver, "xe") == 0)
                        snprintf(st->gpu.name, sizeof(st->gpu.name), "Intel Integrated Graphics (%s)", st->gpu.pci_slot);
                    else if (strcmp(st->gpu.driver, "nvidia") == 0 || strcmp(st->gpu.driver, "nouveau") == 0)
                        snprintf(st->gpu.name, sizeof(st->gpu.name), "NVIDIA Graphics (%s)", st->gpu.pci_slot);
                    else
                        snprintf(st->gpu.name, sizeof(st->gpu.name), "Linux DRM GPU (%s)", st->gpu.driver);
                }
            }
        }

        /* Live GPU busy & VRAM (AMD/DRM sysfs) */
        if (!dash) {
            char p_busy[320], p_vused[320], p_vtot[320];
            int64_t val = 0;
            snprintf(p_busy, sizeof(p_busy), "/sys/class/drm/%s/device/gpu_busy_percent", ent->d_name);
            if (cw_read_file_i64(p_busy, &val)) {
                st->gpu.busy_pct = (double)val;
                st->gpu.has_busy = true;
            }
            snprintf(p_vused, sizeof(p_vused), "/sys/class/drm/%s/device/mem_info_vram_used", ent->d_name);
            snprintf(p_vtot, sizeof(p_vtot), "/sys/class/drm/%s/device/mem_info_vram_total", ent->d_name);
            int64_t vu = 0, vt = 0;
            if (cw_read_file_i64(p_vused, &vu) && cw_read_file_i64(p_vtot, &vt) && vt > 0) {
                st->gpu.vram_used_bytes  = (uint64_t)vu;
                st->gpu.vram_total_bytes = (uint64_t)vt;
                st->gpu.has_vram         = true;
            }
        }
    }
    closedir(dir);

    st->display_count = disp_cnt;
    cw_ring_push(&st->gpu.history, st->gpu.has_busy ? st->gpu.busy_pct : 0.0);
}

static void collect_storage(cw_state_t *st, double dt) {
    /* 1. Physical block devices */
    DIR *dir = opendir("/sys/block");
    double tot_r = 0.0, tot_w = 0.0;

    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != NULL) {
            const char *n = ent->d_name;
            if (n[0] == '.' || strncmp(n, "loop", 4) == 0 ||
                strncmp(n, "ram", 3) == 0 || strncmp(n, "zram", 4) == 0 ||
                strncmp(n, "dm-", 3) == 0 || strncmp(n, "sr", 2) == 0) {
                continue;
            }

            /* Find or allocate disk slot */
            cw_disk_t *dk = NULL;
            for (int i = 0; i < st->disk_count; i++) {
                if (strcmp(st->disks[i].name, n) == 0) {
                    dk = &st->disks[i];
                    break;
                }
            }
            if (!dk && st->disk_count < CW_MAX_DISKS) {
                dk = &st->disks[st->disk_count++];
                memset(dk, 0, sizeof(*dk));
                snprintf(dk->name, sizeof(dk->name), "%s", n);

                char p[256];
                snprintf(p, sizeof(p), "/sys/block/%s/device/model", n);
                if (!cw_read_file_str(p, dk->model, sizeof(dk->model))) {
                    snprintf(dk->model, sizeof(dk->model), "Block Storage (%s)", n);
                }

                int64_t rot = 1;
                snprintf(p, sizeof(p), "/sys/block/%s/queue/rotational", n);
                if (cw_read_file_i64(p, &rot)) dk->is_ssd = (rot == 0);
                else if (strncmp(n, "nvme", 4) == 0) dk->is_ssd = true;

                int64_t sectors = 0;
                snprintf(p, sizeof(p), "/sys/block/%s/size", n);
                if (cw_read_file_i64(p, &sectors) && sectors > 0)
                    dk->size_bytes = (uint64_t)sectors * 512ULL;
            }
            if (!dk) continue;

            /* Read /sys/block/<dev>/stat for live MB/s */
            char pstat[256];
            snprintf(pstat, sizeof(pstat), "/sys/block/%s/stat", n);
            FILE *sf = fopen(pstat, "r");
            if (sf) {
                unsigned long long r_ios = 0, r_mrg = 0, r_sec = 0, r_t = 0;
                unsigned long long w_ios = 0, w_mrg = 0, w_sec = 0;
                if (fscanf(sf, "%llu %llu %llu %llu %llu %llu %llu",
                           &r_ios, &r_mrg, &r_sec, &r_t, &w_ios, &w_mrg, &w_sec) == 7) {
                    if (dk->has_prev && dt > 0.05) {
                        uint64_t dr = (r_sec >= dk->prev_read_sectors) ? (r_sec - dk->prev_read_sectors) : 0;
                        uint64_t dw = (w_sec >= dk->prev_write_sectors) ? (w_sec - dk->prev_write_sectors) : 0;
                        dk->read_mb_s  = ((double)dr * 512.0) / (1024.0 * 1024.0 * dt);
                        dk->write_mb_s = ((double)dw * 512.0) / (1024.0 * 1024.0 * dt);
                    }
                    dk->prev_read_sectors  = r_sec;
                    dk->prev_write_sectors = w_sec;
                    dk->has_prev           = true;
                    tot_r += dk->read_mb_s;
                    tot_w += dk->write_mb_s;
                }
                fclose(sf);
            }
        }
        closedir(dir);
    }

    st->total_disk_read_mb_s  = tot_r;
    st->total_disk_write_mb_s = tot_w;
    cw_ring_push(&st->disk_read_history, tot_r);
    cw_ring_push(&st->disk_write_history, tot_w);

    /* 2. Mounted filesystems via /proc/mounts + statvfs */
    st->mount_count = 0;
    FILE *mf = setmntent("/proc/mounts", "r");
    if (mf) {
        struct mntent *m;
        while ((m = getmntent(mf)) != NULL && st->mount_count < CW_MAX_MOUNTS) {
            if (strncmp(m->mnt_fsname, "/dev/", 5) != 0) continue;
            if (strncmp(m->mnt_fsname, "/dev/loop", 9) == 0) continue;

            /* Skip duplicate mountpoints or snap mounts */
            if (strncmp(m->mnt_dir, "/snap/", 6) == 0) continue;
            bool dup = false;
            for (int i = 0; i < st->mount_count; i++) {
                if (strcmp(st->mounts[i].mountpoint, m->mnt_dir) == 0) {
                    dup = true;
                    break;
                }
            }
            if (dup) continue;

            struct statvfs vfs;
            if (statvfs(m->mnt_dir, &vfs) != 0 || vfs.f_blocks == 0) continue;

            cw_mount_t *mt = &st->mounts[st->mount_count++];
            memset(mt, 0, sizeof(*mt));
            snprintf(mt->device, sizeof(mt->device), "%s", m->mnt_fsname);
            snprintf(mt->mountpoint, sizeof(mt->mountpoint), "%s", m->mnt_dir);
            snprintf(mt->fstype, sizeof(mt->fstype), "%s", m->mnt_type);

            uint64_t frsize = (uint64_t)vfs.f_frsize;
            mt->total_bytes = (uint64_t)vfs.f_blocks * frsize;
            mt->avail_bytes = (uint64_t)vfs.f_bavail * frsize;
            uint64_t free_b = (uint64_t)vfs.f_bfree * frsize;
            mt->used_bytes  = (mt->total_bytes >= free_b) ? (mt->total_bytes - free_b) : 0;
            mt->used_pct    = (mt->total_bytes > 0) ? (100.0 * (double)mt->used_bytes / (double)mt->total_bytes) : 0.0;
        }
        endmntent(mf);
    }
}

static void collect_battery(cw_state_t *st) {
    DIR *dir = opendir("/sys/class/power_supply");
    if (!dir) return;

    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL) {
        if (ent->d_name[0] == '.') continue;
        char base[256], type[32], p[320];
        snprintf(base, sizeof(base), "/sys/class/power_supply/%s", ent->d_name);
        snprintf(p, sizeof(p), "%s/type", base);
        if (!cw_read_file_str(p, type, sizeof(type))) continue;

        if (strcmp(type, "Mains") == 0) {
            int64_t online = 0;
            snprintf(p, sizeof(p), "%s/online", base);
            if (cw_read_file_i64(p, &online)) st->battery.ac_online = (online != 0);
        } else if (strcmp(type, "Battery") == 0) {
            st->battery.present = true;
            snprintf(st->battery.name, sizeof(st->battery.name), "%s", ent->d_name);

            snprintf(p, sizeof(p), "%s/status", base);
            cw_read_file_str(p, st->battery.status, sizeof(st->battery.status));

            int64_t cap = 0;
            snprintf(p, sizeof(p), "%s/capacity", base);
            if (cw_read_file_i64(p, &cap)) st->battery.capacity_pct = (int)cap;

            int64_t pwr = 0, volt = 0, curr = 0;
            snprintf(p, sizeof(p), "%s/voltage_now", base);
            if (cw_read_file_i64(p, &volt) && volt > 0)
                st->battery.voltage_v = (double)volt / 1000000.0;

            snprintf(p, sizeof(p), "%s/power_now", base);
            if (cw_read_file_i64(p, &pwr)) {
                st->battery.power_w = (double)llabs(pwr) / 1000000.0;
            } else {
                snprintf(p, sizeof(p), "%s/current_now", base);
                if (cw_read_file_i64(p, &curr) && st->battery.voltage_v > 0.0) {
                    st->battery.power_w = ((double)llabs(curr) / 1000000.0) * st->battery.voltage_v;
                }
            }

            int64_t efull = 0, edesign = 0, enow = 0;
            snprintf(p, sizeof(p), "%s/energy_full", base);
            bool has_e = cw_read_file_i64(p, &efull);
            snprintf(p, sizeof(p), "%s/energy_full_design", base);
            bool has_d = cw_read_file_i64(p, &edesign);
            snprintf(p, sizeof(p), "%s/energy_now", base);
            cw_read_file_i64(p, &enow);

            if (!has_e || !has_d) {
                snprintf(p, sizeof(p), "%s/charge_full", base);
                has_e = cw_read_file_i64(p, &efull);
                snprintf(p, sizeof(p), "%s/charge_full_design", base);
                has_d = cw_read_file_i64(p, &edesign);
                snprintf(p, sizeof(p), "%s/charge_now", base);
                cw_read_file_i64(p, &enow);
            }

            if (has_e && has_d && edesign > 0) {
                st->battery.health_pct = 100.0 * (double)efull / (double)edesign;
                if (st->battery.health_pct > 100.0) st->battery.health_pct = 100.0;
            }

            if (st->battery.power_w > 0.2 && enow > 0) {
                double wh_now  = (double)enow / 1000000.0;
                double wh_full = (double)efull / 1000000.0;
                if (strcmp(st->battery.status, "Discharging") == 0)
                    st->battery.est_hours_left = wh_now / st->battery.power_w;
                else if (strcmp(st->battery.status, "Charging") == 0 && wh_full > wh_now)
                    st->battery.est_hours_left = (wh_full - wh_now) / st->battery.power_w;
                else
                    st->battery.est_hours_left = 0.0;
            } else {
                st->battery.est_hours_left = 0.0;
            }

            int64_t cyc = 0;
            snprintf(p, sizeof(p), "%s/cycle_count", base);
            if (cw_read_file_i64(p, &cyc) && cyc >= 0) st->battery.cycle_count = (int)cyc;
        }
    }
    closedir(dir);
}

void cw_collect_hw(cw_state_t *st, double dt) {
    collect_hwmon(st);
    collect_gpu_and_drm(st);
    collect_storage(st, dt);
    collect_battery(st);
}
