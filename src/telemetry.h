#ifndef CW_TELEMETRY_H
#define CW_TELEMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CW_HISTORY_LEN      120   /* 2 minutes at 1s interval, strictly in-memory */
#define CW_MAX_CORES        128
#define CW_MAX_DISKS        16
#define CW_MAX_MOUNTS       24
#define CW_MAX_NET_IFACES   24
#define CW_MAX_THERMALS     32
#define CW_MAX_FANS         12
#define CW_MAX_DISPLAYS     8
#define CW_MAX_INPUTS       32
#define CW_MAX_USB          48
#define CW_MAX_PROXIES      8

typedef struct {
    double values[CW_HISTORY_LEN];
    int    head;
    int    count;
    double peak;
    double avg;
} cw_ring_t;

void   cw_ring_init(cw_ring_t *r);
void   cw_ring_push(cw_ring_t *r, double val);
double cw_ring_get(const cw_ring_t *r, int age_from_oldest);
void   cw_ring_clear(cw_ring_t *r);

typedef struct {
    uint64_t user, nice, system, idle, iowait, irq, softirq, steal;
} cw_cpu_raw_t;

typedef struct {
    char         model[128];
    char         vendor[64];
    char         arch[32];
    int          logical_cores;
    int          physical_cores;
    double       usage_pct;
    double       core_pct[CW_MAX_CORES];
    double       freq_cur_mhz;
    double       freq_min_mhz;
    double       freq_max_mhz;
    double       temp_c;
    double       load_1m, load_5m, load_15m;
    uint64_t     ctxt_switches_sec;
    uint64_t     interrupts_sec;
    int          procs_running;
    int          procs_total;
    cw_cpu_raw_t prev_total;
    cw_cpu_raw_t prev_cores[CW_MAX_CORES];
    uint64_t     prev_ctxt;
    uint64_t     prev_intr;
    bool         has_prev;
    cw_ring_t    history;
} cw_cpu_t;

typedef struct {
    uint64_t  total_kb;
    uint64_t  available_kb;
    uint64_t  used_kb;
    uint64_t  free_kb;
    uint64_t  buffers_kb;
    uint64_t  cached_kb;
    uint64_t  dirty_kb;
    uint64_t  swap_total_kb;
    uint64_t  swap_free_kb;
    uint64_t  swap_used_kb;
    double    used_pct;
    double    swap_pct;
    cw_ring_t history;
    cw_ring_t swap_history;
} cw_mem_t;

typedef struct {
    bool      present;
    char      name[128];
    char      driver[64];
    char      pci_slot[32];
    double    busy_pct;
    bool      has_busy;
    uint64_t  vram_used_bytes;
    uint64_t  vram_total_bytes;
    bool      has_vram;
    double    temp_c;
    bool      has_temp;
    double    power_w;
    bool      has_power;
    cw_ring_t history;
} cw_gpu_t;

typedef struct {
    char name[64];
    char status[32];      /* connected / disconnected */
    int  width;
    int  height;
    int  refresh_hz;
    int  mm_width;
    int  mm_height;
    bool primary;
} cw_display_t;

typedef struct {
    char     name[32];
    char     model[96];
    bool     is_ssd;
    uint64_t size_bytes;
    double   temp_c;
    bool     has_temp;
    uint64_t prev_read_sectors;
    uint64_t prev_write_sectors;
    bool     has_prev;
    double   read_mb_s;
    double   write_mb_s;
} cw_disk_t;

typedef struct {
    char     device[96];
    char     mountpoint[128];
    char     fstype[32];
    uint64_t total_bytes;
    uint64_t used_bytes;
    uint64_t avail_bytes;
    double   used_pct;
} cw_mount_t;

typedef enum {
    CW_NET_UNKNOWN = 0,
    CW_NET_WIFI,
    CW_NET_ETHERNET,
    CW_NET_VPN,
    CW_NET_BRIDGE,
    CW_NET_LOOPBACK
} cw_net_kind_t;

typedef struct {
    char          name[32];
    cw_net_kind_t kind;
    bool          is_up;
    bool          has_carrier;
    char          ipv4[64];
    char          ipv6[64];
    char          mac[32];
    int           speed_mbps;
    int           wifi_signal_pct;  /* 0..100 or -1 */
    int           wifi_signal_dbm;  /* e.g. -55 or 0 */
    uint64_t      rx_bytes;
    uint64_t      tx_bytes;
    uint64_t      rx_errors;
    uint64_t      tx_errors;
    uint64_t      prev_rx;
    uint64_t      prev_tx;
    bool          has_prev;
    double        rx_kb_s;
    double        tx_kb_s;
} cw_net_iface_t;

typedef struct {
    char name[32];
    char value[192];
} cw_proxy_entry_t;

typedef struct {
    bool   present;
    char   name[32];
    char   status[32];       /* Charging, Discharging, Full, Not charging */
    int    capacity_pct;
    double power_w;
    double voltage_v;
    double health_pct;       /* energy_full / energy_full_design */
    int    cycle_count;
    bool   ac_online;
    double est_hours_left;   /* >0 if estimable */
} cw_battery_t;

typedef struct {
    char   label[64];
    char   source[48];
    double temp_c;
    double crit_c;
} cw_thermal_t;

typedef struct {
    char label[64];
    char source[48];
    int  rpm;
} cw_fan_t;

typedef enum {
    CW_INPUT_OTHER = 0,
    CW_INPUT_KEYBOARD,
    CW_INPUT_TOUCHPAD,
    CW_INPUT_MOUSE,
    CW_INPUT_AUDIO,
    CW_INPUT_BUTTON
} cw_input_kind_t;

typedef struct {
    char            name[128];
    char            handlers[96];
    cw_input_kind_t kind;
} cw_input_dev_t;

typedef struct {
    char bus_id[32];
    char vendor_id[16];
    char product_id[16];
    char manufacturer[64];
    char product[96];
    char speed_mbps[24];
} cw_usb_dev_t;

typedef struct {
    char     hostname[64];
    char     os_name[96];
    char     kernel[96];
    char     session_type[32];
    char     desktop_env[64];
    uint64_t uptime_sec;
} cw_sysinfo_t;

typedef struct {
    cw_sysinfo_t     sys;
    cw_cpu_t         cpu;
    cw_mem_t         mem;
    cw_gpu_t         gpu;

    cw_display_t     displays[CW_MAX_DISPLAYS];
    int              display_count;

    cw_disk_t        disks[CW_MAX_DISKS];
    int              disk_count;
    double           total_disk_read_mb_s;
    double           total_disk_write_mb_s;
    cw_ring_t        disk_read_history;
    cw_ring_t        disk_write_history;

    cw_mount_t       mounts[CW_MAX_MOUNTS];
    int              mount_count;

    cw_net_iface_t   ifaces[CW_MAX_NET_IFACES];
    int              iface_count;
    bool             vpn_active;
    char             vpn_names[128];
    double           total_net_rx_kb_s;
    double           total_net_tx_kb_s;
    cw_ring_t        net_rx_history;
    cw_ring_t        net_tx_history;

    cw_proxy_entry_t proxies[CW_MAX_PROXIES];
    int              proxy_count;

    cw_battery_t     battery;

    cw_thermal_t     thermals[CW_MAX_THERMALS];
    int              thermal_count;

    cw_fan_t         fans[CW_MAX_FANS];
    int              fan_count;

    cw_input_dev_t   inputs[CW_MAX_INPUTS];
    int              input_count;

    cw_usb_dev_t     usbs[CW_MAX_USB];
    int              usb_count;

    double           last_sample_time;
    uint64_t         sample_count;
} cw_state_t;

/* Lifecycle & sampling (100% read-only, in-memory only) */
void cw_state_init(cw_state_t *st);
void cw_state_sample(cw_state_t *st);
void cw_state_clear_history(cw_state_t *st);

/* Internal collectors */
void cw_collect_hw(cw_state_t *st, double dt);
void cw_collect_net_and_peripherals(cw_state_t *st, double dt);

/* Helpers */
bool cw_read_file_str(const char *path, char *buf, size_t len);
bool cw_read_file_i64(const char *path, int64_t *out);
void cw_format_bytes(uint64_t bytes, char *buf, size_t len);
void cw_format_uptime(uint64_t sec, char *buf, size_t len);
const char *cw_health_verdict(const cw_state_t *st, int *level_out);

#endif /* CW_TELEMETRY_H */
