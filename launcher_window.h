#ifndef LAUNCHER_WINDOW_H
#define LAUNCHER_WINDOW_H

#include <gtk/gtk.h>

/* Set by launcher before closing the window when stdin is a tty.
 * main() will execl("/bin/sh", ...) this string after the event loop exits. */
extern char *g_pending_exec;

typedef struct {
    /* Top-level window */
    GtkWidget *window;

    /* Mode tabs */
    GtkWidget *notebook;

    /* Cloud model frame + radios */
    GtkWidget *opus_radio;
    GtkWidget *sonnet_radio;
    GtkWidget *haiku_radio;

    /* Working directory row */
    GtkWidget *workdir_entry;
    GtkWidget *browse_btn;

    /* API settings widgets */
    GtkWidget *api_url_entry;
    GtkWidget *api_key_entry;    /* GtkPasswordEntry */
    GtkWidget *save_key_check;

    /* Override: current model */
    GtkWidget *override_model_check;
    GtkWidget *override_model_entry;

    /* Override: ANTHROPIC_DEFAULT_OPUS_MODEL */
    GtkWidget *override_opus_check;
    GtkWidget *override_opus_entry;

    /* Override: ANTHROPIC_DEFAULT_SONNET_MODEL */
    GtkWidget *override_sonnet_check;
    GtkWidget *override_sonnet_entry;

    /* Override: ANTHROPIC_DEFAULT_HAIKU_MODEL */
    GtkWidget *override_haiku_check;
    GtkWidget *override_haiku_entry;

    /* Launch button */
    GtkWidget *launch_btn;
} LauncherWindow;

LauncherWindow *launcher_window_new(GtkWidget *window);
void            launcher_window_free(LauncherWindow *self);

#endif /* LAUNCHER_WINDOW_H */
