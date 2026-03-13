#include "config.h"
#include <glib.h>
#include <glib/gstdio.h>
#include <string.h>

/* Default values */
#define DEFAULT_API_URL            "https://api.anthropic.com/v1"
#define DEFAULT_OVERRIDE_MODEL     "claude-sonnet-4-6"
#define DEFAULT_OVERRIDE_OPUS      "claude-opus-4-20250514"
#define DEFAULT_OVERRIDE_SONNET    "claude-sonnet-4-6"
#define DEFAULT_OVERRIDE_HAIKU     "claude-haiku-4-20250514"

#define CONFIG_GROUP               "haiclaude"

AppConfig g_config = {0};

static char *config_file_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "haiclaude", "config", NULL);
}

void config_load(void)
{
    /* Set defaults first */
    g_config.mode               = 0;
    g_config.cloud_model        = 1; /* sonnet */
    g_config.work_dir           = g_strdup(g_get_home_dir());
    g_config.api_url            = g_strdup(DEFAULT_API_URL);
    g_config.api_key            = g_strdup("");
    g_config.save_api_key       = 0;
    g_config.override_model     = 0;
    g_config.override_model_value  = g_strdup(DEFAULT_OVERRIDE_MODEL);
    g_config.override_opus      = 0;
    g_config.override_opus_value   = g_strdup(DEFAULT_OVERRIDE_OPUS);
    g_config.override_sonnet    = 0;
    g_config.override_sonnet_value = g_strdup(DEFAULT_OVERRIDE_SONNET);
    g_config.override_haiku     = 0;
    g_config.override_haiku_value  = g_strdup(DEFAULT_OVERRIDE_HAIKU);

    char *path = config_file_path();
    GKeyFile *kf = g_key_file_new();
    GError   *err = NULL;

    if (!g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, &err)) {
        /* File may simply not exist yet; that is fine */
        g_clear_error(&err);
        g_key_file_unref(kf);
        g_free(path);
        return;
    }

#define LOAD_INT(field, key) \
    do { \
        GError *_e = NULL; \
        int _v = g_key_file_get_integer(kf, CONFIG_GROUP, (key), &_e); \
        if (!_e) g_config.field = _v; \
        g_clear_error(&_e); \
    } while (0)

#define LOAD_STR(field, key) \
    do { \
        GError *_e = NULL; \
        char *_v = g_key_file_get_string(kf, CONFIG_GROUP, (key), &_e); \
        if (!_e && _v) { g_free(g_config.field); g_config.field = _v; } \
        else g_free(_v); \
        g_clear_error(&_e); \
    } while (0)

    LOAD_INT(mode,              "mode");
    LOAD_INT(cloud_model,       "cloud_model");
    LOAD_STR(work_dir,          "work_dir");
    LOAD_STR(api_url,           "api_url");
    LOAD_INT(save_api_key,      "save_api_key");

    if (g_config.save_api_key) {
        LOAD_STR(api_key,       "api_key");
    }

    LOAD_INT(override_model,          "override_model");
    LOAD_STR(override_model_value,    "override_model_value");
    LOAD_INT(override_opus,           "override_opus");
    LOAD_STR(override_opus_value,     "override_opus_value");
    LOAD_INT(override_sonnet,         "override_sonnet");
    LOAD_STR(override_sonnet_value,   "override_sonnet_value");
    LOAD_INT(override_haiku,          "override_haiku");
    LOAD_STR(override_haiku_value,    "override_haiku_value");

#undef LOAD_INT
#undef LOAD_STR

    g_key_file_unref(kf);
    g_free(path);
}

void config_save(void)
{
    char *path = config_file_path();

    /* Ensure the directory exists */
    char *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0700);
    g_free(dir);

    GKeyFile *kf = g_key_file_new();

    g_key_file_set_integer(kf, CONFIG_GROUP, "mode",              g_config.mode);
    g_key_file_set_integer(kf, CONFIG_GROUP, "cloud_model",       g_config.cloud_model);
    g_key_file_set_string (kf, CONFIG_GROUP, "work_dir",          g_config.work_dir  ? g_config.work_dir  : "");
    g_key_file_set_string (kf, CONFIG_GROUP, "api_url",           g_config.api_url   ? g_config.api_url   : DEFAULT_API_URL);
    g_key_file_set_integer(kf, CONFIG_GROUP, "save_api_key",      g_config.save_api_key);

    if (g_config.save_api_key) {
        g_key_file_set_string(kf, CONFIG_GROUP, "api_key",        g_config.api_key   ? g_config.api_key   : "");
    }

    g_key_file_set_integer(kf, CONFIG_GROUP, "override_model",        g_config.override_model);
    g_key_file_set_string (kf, CONFIG_GROUP, "override_model_value",  g_config.override_model_value  ? g_config.override_model_value  : DEFAULT_OVERRIDE_MODEL);
    g_key_file_set_integer(kf, CONFIG_GROUP, "override_opus",         g_config.override_opus);
    g_key_file_set_string (kf, CONFIG_GROUP, "override_opus_value",   g_config.override_opus_value   ? g_config.override_opus_value   : DEFAULT_OVERRIDE_OPUS);
    g_key_file_set_integer(kf, CONFIG_GROUP, "override_sonnet",       g_config.override_sonnet);
    g_key_file_set_string (kf, CONFIG_GROUP, "override_sonnet_value", g_config.override_sonnet_value ? g_config.override_sonnet_value : DEFAULT_OVERRIDE_SONNET);
    g_key_file_set_integer(kf, CONFIG_GROUP, "override_haiku",        g_config.override_haiku);
    g_key_file_set_string (kf, CONFIG_GROUP, "override_haiku_value",  g_config.override_haiku_value  ? g_config.override_haiku_value  : DEFAULT_OVERRIDE_HAIKU);

    GError *err = NULL;
    if (!g_key_file_save_to_file(kf, path, &err)) {
        g_warning("Failed to save config: %s", err ? err->message : "unknown");
        g_clear_error(&err);
    }

    g_key_file_unref(kf);
    g_free(path);
}

void config_free(void)
{
    g_free(g_config.work_dir);           g_config.work_dir = NULL;
    g_free(g_config.api_url);            g_config.api_url = NULL;
    g_free(g_config.api_key);            g_config.api_key = NULL;
    g_free(g_config.override_model_value);  g_config.override_model_value = NULL;
    g_free(g_config.override_opus_value);   g_config.override_opus_value = NULL;
    g_free(g_config.override_sonnet_value); g_config.override_sonnet_value = NULL;
    g_free(g_config.override_haiku_value);  g_config.override_haiku_value = NULL;
}
