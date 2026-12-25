#include "telemetry.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void test_ring_buffer(void) {
    cw_ring_t r;
    cw_ring_init(&r);
    assert(r.count == 0);
    assert(cw_ring_get(&r, 0) == 0.0);

    for (int i = 1; i <= 150; i++) {
        cw_ring_push(&r, (double)i);
    }
    assert(r.count == CW_HISTORY_LEN);
    assert(fabs(cw_ring_get(&r, 0) - 31.0) < 1e-6);
    assert(fabs(cw_ring_get(&r, CW_HISTORY_LEN - 1) - 150.0) < 1e-6);
    assert(fabs(r.peak - 150.0) < 1e-6);

    cw_ring_clear(&r);
    assert(r.count == 0);
    printf("[PASS] ring buffer\n");
}

static void test_formatters(void) {
    char buf[64];
    cw_format_bytes(512, buf, sizeof(buf));
    assert(strcmp(buf, "512 B") == 0);

    cw_format_bytes(1024ULL * 1024ULL * 1024ULL * 16ULL, buf, sizeof(buf));
    assert(strcmp(buf, "16.0 GiB") == 0);

    cw_format_uptime(3665, buf, sizeof(buf));
    assert(strcmp(buf, "1h 1m 5s") == 0);
    printf("[PASS] formatters\n");
}

static void test_live_collectors(void) {
    cw_state_t st;
    cw_state_init(&st);
    cw_state_sample(&st);
    usleep(120000);
    cw_state_sample(&st);

    assert(st.cpu.logical_cores >= 1);
    assert(st.mem.total_kb > 0);
    assert(st.cpu.usage_pct >= 0.0 && st.cpu.usage_pct <= 100.0);
    assert(st.mem.used_pct >= 0.0 && st.mem.used_pct <= 100.0);
    assert(st.sys.hostname[0] != '\0');
    assert(st.sys.kernel[0] != '\0');
    assert(st.iface_count >= 1);

    printf("[PASS] live collectors: CPU='%s' (%d threads, %.1f%%, %.1fC) | RAM=%.1f%% | GPU=%s | Disks=%d | Mounts=%d | Nets=%d | VPN=%s | Bat=%d%% | Thermals=%d | Fans=%d | Inputs=%d | USB=%d\n",
           st.cpu.model, st.cpu.logical_cores, st.cpu.usage_pct, st.cpu.temp_c,
           st.mem.used_pct, st.gpu.present ? st.gpu.driver : "none",
           st.disk_count, st.mount_count, st.iface_count,
           st.vpn_active ? st.vpn_names : "none",
           st.battery.present ? st.battery.capacity_pct : -1,
           st.thermal_count, st.fan_count, st.input_count, st.usb_count);
}

int main(void) {
    test_ring_buffer();
    test_formatters();
    test_live_collectors();
    printf("All telemetry tests passed!\n");
    return 0;
}
