#include <gtk/gtk.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "launcher_window.h"
#include "config.h"

/* Defined here; declared extern in launcher_window.h */
char *g_pending_exec = NULL;

#define APP_ID          "com.anthropic.haiclaude"
#define DEFAULT_WIDTH   520

static void activate(GtkApplication *app, gpointer user_data)
{
    (void)user_data;

    GtkWidget *window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window), "HaiClaude Launcher");
    gtk_window_set_default_size(GTK_WINDOW(window), DEFAULT_WIDTH, -1);

    launcher_window_new(window);

    gtk_widget_set_visible(window, TRUE);
}

int main(int argc, char *argv[])
{
    GtkApplication *app;
    int status;

    app = gtk_application_new(APP_ID, G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);

    status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);

    config_free();

    /* If the user chose to launch in the current terminal, exec the command
     * after the GTK event loop has exited so the terminal is no longer owned
     * by the launcher process. */
    if (g_pending_exec) {
        execl("/bin/sh", "sh", "-c", g_pending_exec, (char *)NULL);
        perror("execl");
        return 1;
    }

    return status;
}
