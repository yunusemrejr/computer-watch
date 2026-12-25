#ifndef CW_WIDGETS_H
#define CW_WIDGETS_H

#include "telemetry.h"
#include <gtk/gtk.h>

typedef struct {
    double r, g, b;
} cw_rgb_t;

/* Live Oscilloscope / Strip-Chart Widget (1 or 2 traces on classic phosphor grid) */
typedef struct {
    GtkWidget      *area;
    const cw_ring_t *series1;
    const cw_ring_t *series2;   /* optional */
    cw_rgb_t        col1;
    cw_rgb_t        col2;
    char            label1[48];
    char            label2[48];
    char            unit[16];
    double          fixed_max;  /* >0 for fixed Y max (e.g. 100.0), <=0 for auto-scale */
} cw_scope_t;

cw_scope_t *cw_scope_new(const cw_ring_t *s1, cw_rgb_t c1, const char *l1,
                         const cw_ring_t *s2, cw_rgb_t c2, const char *l2,
                         const char *unit, double fixed_max, int min_h);

/* Segmented Early-2000s LED Bar Meter */
typedef struct {
    GtkWidget *area;
    double     pct;       /* 0..100 */
    char       left_text[64];
    char       right_text[64];
    cw_rgb_t   accent;
    bool       use_heat_colors; /* green -> amber -> red */
} cw_ledbar_t;

cw_ledbar_t *cw_ledbar_new(bool use_heat_colors, cw_rgb_t accent, int min_h);
void         cw_ledbar_set(cw_ledbar_t *b, double pct, const char *left_txt, const char *right_txt);

/* Donut / Segmented Ring Gauge */
typedef struct {
    GtkWidget *area;
    double     pct;
    char       center_text[32];
    char       sub_text[48];
    cw_rgb_t   accent;
} cw_donut_t;

cw_donut_t *cw_donut_new(cw_rgb_t accent, int size);
void        cw_donut_set(cw_donut_t *d, double pct, const char *center_txt, const char *sub_txt);

/* Per-Core CPU Live Bar Grid */
typedef struct {
    GtkWidget        *area;
    const cw_cpu_t   *cpu;
} cw_coregrid_t;

cw_coregrid_t *cw_coregrid_new(const cw_cpu_t *cpu, int min_h);

/* Custom Pixel-Sharp Vector Icons (drawn in Cairo, zero emoji) */
typedef enum {
    CW_ICON_OVERVIEW = 0,
    CW_ICON_CPU,
    CW_ICON_RAM,
    CW_ICON_GPU,
    CW_ICON_STORAGE,
    CW_ICON_NETWORK,
    CW_ICON_BATTERY,
    CW_ICON_PERIPHERALS
} cw_icon_kind_t;

GtkWidget *cw_icon_widget_new(cw_icon_kind_t kind, int size);

#endif /* CW_WIDGETS_H */
