#include "theme.h"
#include "ui.h"

#include <cairo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void capture_all_tabs(cw_app_t *app, const char *dir) {
    mkdir(dir, 0755);

    /* Collect several live samples so oscilloscopes show real live traces */
    for (int i = 0; i < 16; i++) {
        cw_state_sample(&app->state);
        usleep(60000);
    }
    cw_app_refresh(app);

    int npages = gtk_notebook_get_n_pages(GTK_NOTEBOOK(app->notebook));
    for (int p = 0; p < npages; p++) {
        gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), p);
        while (gtk_events_pending()) gtk_main_iteration();
        usleep(40000);
        while (gtk_events_pending()) gtk_main_iteration();

        int w = gtk_widget_get_allocated_width(app->window);
        int h = gtk_widget_get_allocated_height(app->window);
        if (w < 100 || h < 100) { w = 1200; h = 780; }

        cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
        cairo_t *cr = cairo_create(surf);
        gtk_widget_draw(app->window, cr);

        char path[512];
        snprintf(path, sizeof(path), "%s/tab_%d.png", dir, p);
        cairo_surface_write_to_png(surf, path);
        printf("Saved %s (%dx%d)\n", path, w, h);

        cairo_destroy(cr);
        cairo_surface_destroy(surf);
    }
}

int main(int argc, char **argv) {
    const char *screenshot_dir = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--screenshot-dir") == 0 && i + 1 < argc) {
            screenshot_dir = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Computer Watch — Linux-native read-only system monitor\n"
                   "Usage: computer-watch [--screenshot-dir <dir>]\n");
            return 0;
        }
    }

    g_set_prgname("computer-watch");
    gtk_init(&argc, &argv);
    cw_theme_apply();

    cw_app_t *app = cw_app_create();
    gtk_widget_show_all(app->window);

    if (screenshot_dir) {
        capture_all_tabs(app, screenshot_dir);
        cw_app_destroy(app);
        return 0;
    }

    gtk_main();
    cw_app_destroy(app);
    return 0;
}
