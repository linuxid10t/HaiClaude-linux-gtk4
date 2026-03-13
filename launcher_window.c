#include "launcher_window.h"
#include "config.h"
#include "terminal_utils.h"

#include <gtk/gtk.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <gio/gio.h>

#include <stdio.h>
#include <string.h>
#include <unistd.h>


/* -------------------------------------------------------------------------
 * Shell escaping: wrap in single quotes, escape embedded single quotes
 * as '\''.
 * Caller owns the returned string (g_free it).
 * ---------------------------------------------------------------------- */
static char *shell_escape(const char *s)
{
    if (!s) s = "";
    GString *out = g_string_new("'");
    for (const char *p = s; *p; p++) {
        if (*p == '\'')
            g_string_append(out, "'\\''");
        else
            g_string_append_c(out, *p);
    }
    g_string_append_c(out, '\'');
    return g_string_free(out, FALSE);
}

/* -------------------------------------------------------------------------
 * find_claude: check known fixed locations, then PATH.
 * ---------------------------------------------------------------------- */
static char *find_claude(void)
{
    const char *home = g_get_home_dir();

    const char *suffixes[] = {
        "/.npm-global/bin/claude",
        "/.local/bin/claude",
        NULL
    };
    for (int i = 0; suffixes[i]; i++) {
        char *candidate = g_strconcat(home, suffixes[i], NULL);
        if (g_file_test(candidate, G_FILE_TEST_IS_EXECUTABLE)) {
            return candidate;
        }
        g_free(candidate);
    }

    if (g_file_test("/usr/local/bin/claude", G_FILE_TEST_IS_EXECUTABLE)) {
        return g_strdup("/usr/local/bin/claude");
    }

    char *found = g_find_program_in_path("claude");
    if (found) return found;

    return g_strdup("claude");
}

/* -------------------------------------------------------------------------
 * build_command: builds the shell command string.
 * Caller must g_free the returned string.
 * ---------------------------------------------------------------------- */
static char *build_command(LauncherWindow *self)
{
    GString *cmd = g_string_new(NULL);

    /* Working directory */
    const char *raw_workdir = gtk_editable_get_text(GTK_EDITABLE(self->workdir_entry));
    char *workdir = g_strdup(raw_workdir);
    g_strstrip(workdir);
    if (workdir && workdir[0] != '\0') {
        char *esc = shell_escape(workdir);
        g_string_append_printf(cmd, "cd %s && ", esc);
        g_free(esc);
    }
    g_free(workdir);

    char *claude_bin = find_claude();

    /* Page 0 = Cloud, Page 1 = API */
    gint page = gtk_notebook_get_current_page(GTK_NOTEBOOK(self->notebook));

    if (page == 0) {
        /* Cloud mode */
        g_string_append(cmd, "unset ANTHROPIC_API_KEY && ");
        g_string_append(cmd, claude_bin);

        if (gtk_check_button_get_active(GTK_CHECK_BUTTON(self->sonnet_radio))) {
            g_string_append(cmd, " --model sonnet");
        } else if (gtk_check_button_get_active(GTK_CHECK_BUTTON(self->haiku_radio))) {
            g_string_append(cmd, " --model haiku");
        } else {
            g_string_append(cmd, " --model opus");
        }
    } else {
        /* API mode */
        const char *api_url = gtk_editable_get_text(GTK_EDITABLE(self->api_url_entry));
        const char *api_key = gtk_editable_get_text(GTK_EDITABLE(self->api_key_entry));

        g_string_append(cmd,
            "trap 'mv \"$HOME/.claude/.credentials.json.bak\" "
            "\"$HOME/.claude/.credentials.json\" 2>/dev/null' EXIT; ");
        g_string_append(cmd,
            "mv \"$HOME/.claude/.credentials.json\" "
            "\"$HOME/.claude/.credentials.json.bak\" 2>/dev/null; ");

        char *esc_url = shell_escape(api_url);
        char *esc_key = shell_escape(api_key);
        g_string_append_printf(cmd, "ANTHROPIC_BASE_URL=%s ANTHROPIC_API_KEY=%s",
                               esc_url, esc_key);
        g_free(esc_url);
        g_free(esc_key);

        /* Env overrides */
        if (gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_opus_check))) {
            const char *v = gtk_editable_get_text(GTK_EDITABLE(self->override_opus_entry));
            if (v && v[0] != '\0') {
                char *esc = shell_escape(v);
                g_string_append_printf(cmd, " ANTHROPIC_DEFAULT_OPUS_MODEL=%s", esc);
                g_free(esc);
            }
        }
        if (gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_sonnet_check))) {
            const char *v = gtk_editable_get_text(GTK_EDITABLE(self->override_sonnet_entry));
            if (v && v[0] != '\0') {
                char *esc = shell_escape(v);
                g_string_append_printf(cmd, " ANTHROPIC_DEFAULT_SONNET_MODEL=%s", esc);
                g_free(esc);
            }
        }
        if (gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_haiku_check))) {
            const char *v = gtk_editable_get_text(GTK_EDITABLE(self->override_haiku_entry));
            if (v && v[0] != '\0') {
                char *esc = shell_escape(v);
                g_string_append_printf(cmd, " ANTHROPIC_DEFAULT_HAIKU_MODEL=%s", esc);
                g_free(esc);
            }
        }

        g_string_append_printf(cmd, " %s", claude_bin);

        /* --model override */
        if (gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_model_check))) {
            const char *v = gtk_editable_get_text(GTK_EDITABLE(self->override_model_entry));
            if (v && v[0] != '\0') {
                char *esc = shell_escape(v);
                g_string_append_printf(cmd, " --model %s", esc);
                g_free(esc);
            }
        }
    }

    g_free(claude_bin);
    return g_string_free(cmd, FALSE);
}

/* -------------------------------------------------------------------------
 * launch_in_terminal: spawn terminal with bash -l -c <cmd>
 * ---------------------------------------------------------------------- */
static void launch_in_terminal(LauncherWindow *self, const char *cmd)
{
    char *term_path = find_terminal_executable();
    if (!term_path) {
        GtkAlertDialog *alert = gtk_alert_dialog_new("%s", "No terminal emulator found");
        gtk_alert_dialog_set_detail(alert,
            "Install xterm, alacritty, kitty, gnome-terminal, or set $TERMINAL.");
        gtk_alert_dialog_show(alert, GTK_WINDOW(self->window));
        g_object_unref(alert);
        return;
    }

    char *term_name = g_path_get_basename(term_path);

    char *argv_arr[8];
    int  argc = 0;
    argv_arr[argc++] = term_path;

    if (strcmp(term_name, "gnome-terminal") == 0) {
        argv_arr[argc++] = "--";
        argv_arr[argc++] = "bash";
        argv_arr[argc++] = "-l";
        argv_arr[argc++] = "-c";
        argv_arr[argc++] = (char *)cmd;
    } else if (strcmp(term_name, "kitty") == 0) {
        argv_arr[argc++] = "bash";
        argv_arr[argc++] = "-l";
        argv_arr[argc++] = "-c";
        argv_arr[argc++] = (char *)cmd;
    } else {
        argv_arr[argc++] = "-e";
        argv_arr[argc++] = "bash";
        argv_arr[argc++] = "-l";
        argv_arr[argc++] = "-c";
        argv_arr[argc++] = (char *)cmd;
    }
    argv_arr[argc] = NULL;

    GError *err = NULL;
    if (!g_spawn_async(NULL, argv_arr, NULL,
                       G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, &err)) {
        GtkAlertDialog *alert = gtk_alert_dialog_new("%s", "Failed to launch terminal");
        gtk_alert_dialog_set_detail(alert, err ? err->message : "Unknown error");
        gtk_alert_dialog_show(alert, GTK_WINDOW(self->window));
        g_object_unref(alert);
        g_clear_error(&err);
    }

    g_free(term_name);
    g_free(term_path);
}

/* -------------------------------------------------------------------------
 * save_settings / load_settings
 * ---------------------------------------------------------------------- */
static void save_settings(LauncherWindow *self)
{
    g_config.mode = gtk_notebook_get_current_page(GTK_NOTEBOOK(self->notebook));

    if (gtk_check_button_get_active(GTK_CHECK_BUTTON(self->opus_radio)))
        g_config.cloud_model = 0;
    else if (gtk_check_button_get_active(GTK_CHECK_BUTTON(self->haiku_radio)))
        g_config.cloud_model = 2;
    else
        g_config.cloud_model = 1;

    g_free(g_config.work_dir);
    g_config.work_dir = g_strdup(gtk_editable_get_text(GTK_EDITABLE(self->workdir_entry)));

    g_free(g_config.api_url);
    g_config.api_url = g_strdup(gtk_editable_get_text(GTK_EDITABLE(self->api_url_entry)));

    g_config.save_api_key = gtk_check_button_get_active(GTK_CHECK_BUTTON(self->save_key_check)) ? 1 : 0;
    if (g_config.save_api_key) {
        g_free(g_config.api_key);
        g_config.api_key = g_strdup(gtk_editable_get_text(GTK_EDITABLE(self->api_key_entry)));
    } else {
        g_free(g_config.api_key);
        g_config.api_key = g_strdup("");
    }

    g_config.override_model = gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_model_check)) ? 1 : 0;
    g_free(g_config.override_model_value);
    g_config.override_model_value = g_strdup(gtk_editable_get_text(GTK_EDITABLE(self->override_model_entry)));

    g_config.override_opus = gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_opus_check)) ? 1 : 0;
    g_free(g_config.override_opus_value);
    g_config.override_opus_value = g_strdup(gtk_editable_get_text(GTK_EDITABLE(self->override_opus_entry)));

    g_config.override_sonnet = gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_sonnet_check)) ? 1 : 0;
    g_free(g_config.override_sonnet_value);
    g_config.override_sonnet_value = g_strdup(gtk_editable_get_text(GTK_EDITABLE(self->override_sonnet_entry)));

    g_config.override_haiku = gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_haiku_check)) ? 1 : 0;
    g_free(g_config.override_haiku_value);
    g_config.override_haiku_value = g_strdup(gtk_editable_get_text(GTK_EDITABLE(self->override_haiku_entry)));

    config_save();
}

static void load_settings(LauncherWindow *self)
{
    /* Mode (notebook page) */
    gtk_notebook_set_current_page(GTK_NOTEBOOK(self->notebook), g_config.mode);

    /* Cloud model */
    if (g_config.cloud_model == 0)
        gtk_check_button_set_active(GTK_CHECK_BUTTON(self->opus_radio), TRUE);
    else if (g_config.cloud_model == 2)
        gtk_check_button_set_active(GTK_CHECK_BUTTON(self->haiku_radio), TRUE);
    else
        gtk_check_button_set_active(GTK_CHECK_BUTTON(self->sonnet_radio), TRUE);

    /* Working directory */
    if (g_config.work_dir)
        gtk_editable_set_text(GTK_EDITABLE(self->workdir_entry), g_config.work_dir);

    /* API settings */
    if (g_config.api_url)
        gtk_editable_set_text(GTK_EDITABLE(self->api_url_entry), g_config.api_url);
    if (g_config.api_key && g_config.save_api_key)
        gtk_editable_set_text(GTK_EDITABLE(self->api_key_entry), g_config.api_key);

    gtk_check_button_set_active(GTK_CHECK_BUTTON(self->save_key_check),
                                g_config.save_api_key ? TRUE : FALSE);

    /* Overrides */
    gtk_check_button_set_active(GTK_CHECK_BUTTON(self->override_model_check),
                                g_config.override_model ? TRUE : FALSE);
    if (g_config.override_model_value)
        gtk_editable_set_text(GTK_EDITABLE(self->override_model_entry), g_config.override_model_value);

    gtk_check_button_set_active(GTK_CHECK_BUTTON(self->override_opus_check),
                                g_config.override_opus ? TRUE : FALSE);
    if (g_config.override_opus_value)
        gtk_editable_set_text(GTK_EDITABLE(self->override_opus_entry), g_config.override_opus_value);

    gtk_check_button_set_active(GTK_CHECK_BUTTON(self->override_sonnet_check),
                                g_config.override_sonnet ? TRUE : FALSE);
    if (g_config.override_sonnet_value)
        gtk_editable_set_text(GTK_EDITABLE(self->override_sonnet_entry), g_config.override_sonnet_value);

    gtk_check_button_set_active(GTK_CHECK_BUTTON(self->override_haiku_check),
                                g_config.override_haiku ? TRUE : FALSE);
    if (g_config.override_haiku_value)
        gtk_editable_set_text(GTK_EDITABLE(self->override_haiku_entry), g_config.override_haiku_value);
}

/* -------------------------------------------------------------------------
 * Override checkbox toggle: show/hide the paired entry
 * ---------------------------------------------------------------------- */
static void on_override_check_toggled(GtkCheckButton *check, gpointer user_data)
{
    GtkWidget *entry = GTK_WIDGET(user_data);
    gtk_widget_set_visible(entry, gtk_check_button_get_active(check));
}

/* -------------------------------------------------------------------------
 * Browse button: async GtkFileDialog
 * ---------------------------------------------------------------------- */
static void on_folder_chosen(GObject *source, GAsyncResult *result, gpointer user_data)
{
    GtkFileDialog  *dialog = GTK_FILE_DIALOG(source);
    LauncherWindow *self   = (LauncherWindow *)user_data;
    GError         *err    = NULL;

    GFile *file = gtk_file_dialog_select_folder_finish(dialog, result, &err);
    if (file) {
        char *path = g_file_get_path(file);
        if (path) {
            gtk_editable_set_text(GTK_EDITABLE(self->workdir_entry), path);
            g_free(path);
        }
        g_object_unref(file);
    } else {
        g_clear_error(&err);
    }

    g_object_unref(dialog);
}

static void on_browse_clicked(GtkButton *btn, gpointer user_data)
{
    (void)btn;
    LauncherWindow *self = (LauncherWindow *)user_data;

    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_select_folder(dialog, GTK_WINDOW(self->window),
                                  NULL, on_folder_chosen, self);
}

/* -------------------------------------------------------------------------
 * Launch button handler
 * ---------------------------------------------------------------------- */
static void on_launch_clicked(GtkButton *btn, gpointer user_data)
{
    (void)btn;
    LauncherWindow *self = (LauncherWindow *)user_data;

    /* --- Validation --- */
    const char *raw_wd = gtk_editable_get_text(GTK_EDITABLE(self->workdir_entry));
    char *wd = g_strdup(raw_wd);
    g_strstrip(wd);
    if (wd[0] != '\0' && !g_file_test(wd, G_FILE_TEST_IS_DIR)) {
        GtkAlertDialog *alert = gtk_alert_dialog_new("%s", "Invalid working directory");
        gtk_alert_dialog_set_detail(alert,
            "The specified working directory does not exist.");
        gtk_alert_dialog_show(alert, GTK_WINDOW(self->window));
        g_object_unref(alert);
        g_free(wd);
        return;
    }
    g_free(wd);

    /* API mode validation */
    gint page = gtk_notebook_get_current_page(GTK_NOTEBOOK(self->notebook));
    if (page == 1) {
        const char *url = gtk_editable_get_text(GTK_EDITABLE(self->api_url_entry));
        const char *key = gtk_editable_get_text(GTK_EDITABLE(self->api_key_entry));

        if (!url || url[0] == '\0') {
            GtkAlertDialog *alert = gtk_alert_dialog_new("%s", "API URL is required");
            gtk_alert_dialog_set_detail(alert, "Please enter the Anthropic API base URL.");
            gtk_alert_dialog_show(alert, GTK_WINDOW(self->window));
            g_object_unref(alert);
            return;
        }
        if (!key || key[0] == '\0') {
            GtkAlertDialog *alert = gtk_alert_dialog_new("%s", "API Key is required");
            gtk_alert_dialog_set_detail(alert, "Please enter your Anthropic API key.");
            gtk_alert_dialog_show(alert, GTK_WINDOW(self->window));
            g_object_unref(alert);
            return;
        }
    }

    /* --- Save settings --- */
    save_settings(self);

    /* --- Build command --- */
    char *cmd = build_command(self);

    /* --- Launch --- */
    if (isatty(STDIN_FILENO)) {
        g_free(g_pending_exec);
        g_pending_exec = cmd;
        gtk_window_close(GTK_WINDOW(self->window));
    } else {
        launch_in_terminal(self, cmd);
        g_free(cmd);
        gtk_window_close(GTK_WINDOW(self->window));
    }
}

/* -------------------------------------------------------------------------
 * Helper: create a labelled override row (check + indented entry).
 * ---------------------------------------------------------------------- */
static GtkWidget *make_override_row(const char *label,
                                    const char *default_text,
                                    GtkWidget **check_out,
                                    GtkWidget **entry_out)
{
    GtkWidget *vbox  = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *check = gtk_check_button_new_with_label(label);
    GtkWidget *entry = gtk_entry_new();

    gtk_editable_set_text(GTK_EDITABLE(entry), default_text ? default_text : "");
    gtk_widget_set_margin_start(entry, 16);
    gtk_widget_set_visible(entry, FALSE);

    gtk_box_append(GTK_BOX(vbox), check);
    gtk_box_append(GTK_BOX(vbox), entry);

    g_signal_connect(check, "toggled", G_CALLBACK(on_override_check_toggled), entry);

    *check_out = check;
    *entry_out = entry;
    return vbox;
}

/* -------------------------------------------------------------------------
 * launcher_window_new: build the complete UI with notebook tabs
 * ---------------------------------------------------------------------- */
LauncherWindow *launcher_window_new(GtkWidget *window)
{
    LauncherWindow *self = g_new0(LauncherWindow, 1);
    self->window = window;

    config_load();

    /* Main vertical box */
    GtkWidget *main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(main_box, 12);
    gtk_widget_set_margin_end(main_box, 12);
    gtk_widget_set_margin_top(main_box, 12);
    gtk_widget_set_margin_bottom(main_box, 12);

    gtk_window_set_child(GTK_WINDOW(window), main_box);

    /* ---- Notebook for Cloud/API tabs ---- */
    self->notebook = gtk_notebook_new();
    gtk_box_append(GTK_BOX(main_box), self->notebook);

    /* ---- Cloud tab ---- */
    GtkWidget *cloud_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(cloud_page, 8);
    gtk_widget_set_margin_bottom(cloud_page, 8);

    /* Model frame inside cloud tab */
    GtkWidget *model_frame = gtk_frame_new("Model");
    GtkWidget *model_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_start(model_box, 8);
    gtk_widget_set_margin_end(model_box, 8);
    gtk_widget_set_margin_top(model_box, 4);
    gtk_widget_set_margin_bottom(model_box, 8);

    self->opus_radio   = gtk_check_button_new_with_label("Opus");
    self->sonnet_radio = gtk_check_button_new_with_label("Sonnet");
    self->haiku_radio  = gtk_check_button_new_with_label("Haiku");

    gtk_check_button_set_group(GTK_CHECK_BUTTON(self->sonnet_radio),
                               GTK_CHECK_BUTTON(self->opus_radio));
    gtk_check_button_set_group(GTK_CHECK_BUTTON(self->haiku_radio),
                               GTK_CHECK_BUTTON(self->opus_radio));

    gtk_box_append(GTK_BOX(model_box), self->opus_radio);
    gtk_box_append(GTK_BOX(model_box), self->sonnet_radio);
    gtk_box_append(GTK_BOX(model_box), self->haiku_radio);

    gtk_frame_set_child(GTK_FRAME(model_frame), model_box);
    gtk_box_append(GTK_BOX(cloud_page), model_frame);

    GtkWidget *cloud_label = gtk_label_new("Cloud");
    gtk_notebook_append_page(GTK_NOTEBOOK(self->notebook), cloud_page, cloud_label);

    /* ---- API tab ---- */
    GtkWidget *api_page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_top(api_page, 8);
    gtk_widget_set_margin_bottom(api_page, 8);

    /* API URL */
    GtkWidget *url_label = gtk_label_new("API URL:");
    gtk_widget_set_halign(url_label, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(api_page), url_label);

    self->api_url_entry = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(self->api_url_entry), "https://api.anthropic.com/v1");
    gtk_box_append(GTK_BOX(api_page), self->api_url_entry);

    /* API Key */
    GtkWidget *key_label = gtk_label_new("API Key:");
    gtk_widget_set_halign(key_label, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(api_page), key_label);

    self->api_key_entry = gtk_password_entry_new();
    gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(self->api_key_entry), TRUE);
    gtk_box_append(GTK_BOX(api_page), self->api_key_entry);

    /* Remember key */
    self->save_key_check = gtk_check_button_new_with_label("Remember key");
    gtk_box_append(GTK_BOX(api_page), self->save_key_check);

    /* Overrides */
    GtkWidget *override_label = gtk_label_new("Overrides:");
    gtk_widget_set_halign(override_label, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(api_page), override_label);

    GtkWidget *row;

    row = make_override_row("Override current model",
                            "claude-sonnet-4-6",
                            &self->override_model_check,
                            &self->override_model_entry);
    gtk_box_append(GTK_BOX(api_page), row);

    row = make_override_row("Override ANTHROPIC_DEFAULT_OPUS_MODEL",
                            "claude-opus-4-20250514",
                            &self->override_opus_check,
                            &self->override_opus_entry);
    gtk_box_append(GTK_BOX(api_page), row);

    row = make_override_row("Override ANTHROPIC_DEFAULT_SONNET_MODEL",
                            "claude-sonnet-4-6",
                            &self->override_sonnet_check,
                            &self->override_sonnet_entry);
    gtk_box_append(GTK_BOX(api_page), row);

    row = make_override_row("Override ANTHROPIC_DEFAULT_HAIKU_MODEL",
                            "claude-haiku-4-20250514",
                            &self->override_haiku_check,
                            &self->override_haiku_entry);
    gtk_box_append(GTK_BOX(api_page), row);

    GtkWidget *api_label = gtk_label_new("API");
    gtk_notebook_append_page(GTK_NOTEBOOK(self->notebook), api_page, api_label);

    /* ---- Working directory row (below notebook) ---- */
    GtkWidget *wd_label = gtk_label_new("Working directory:");
    gtk_widget_set_halign(wd_label, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(main_box), wd_label);

    GtkWidget *wd_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    self->workdir_entry = gtk_entry_new();
    gtk_widget_set_hexpand(self->workdir_entry, TRUE);
    self->browse_btn = gtk_button_new_with_label("Browse…");
    gtk_box_append(GTK_BOX(wd_row), self->workdir_entry);
    gtk_box_append(GTK_BOX(wd_row), self->browse_btn);
    gtk_box_append(GTK_BOX(main_box), wd_row);

    g_signal_connect(self->browse_btn, "clicked", G_CALLBACK(on_browse_clicked), self);

    /* ---- Launch button ---- */
    self->launch_btn = gtk_button_new_with_label("Launch");
    gtk_widget_set_hexpand(self->launch_btn, TRUE);
    g_signal_connect(self->launch_btn, "clicked", G_CALLBACK(on_launch_clicked), self);
    gtk_box_append(GTK_BOX(main_box), self->launch_btn);

    /* ---- Load settings ---- */
    load_settings(self);

    /* Restore override entry visibility */
    gtk_widget_set_visible(self->override_model_entry,
        gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_model_check)));
    gtk_widget_set_visible(self->override_opus_entry,
        gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_opus_check)));
    gtk_widget_set_visible(self->override_sonnet_entry,
        gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_sonnet_check)));
    gtk_widget_set_visible(self->override_haiku_entry,
        gtk_check_button_get_active(GTK_CHECK_BUTTON(self->override_haiku_check)));

    return self;
}

void launcher_window_free(LauncherWindow *self)
{
    g_free(self);
}
