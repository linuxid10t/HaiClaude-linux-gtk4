#ifndef CONFIG_H
#define CONFIG_H

#include <glib.h>

typedef struct {
    /* Mode: 0 = cloud, 1 = api */
    int   mode;

    /* Cloud mode model: 0 = opus, 1 = sonnet, 2 = haiku */
    int   cloud_model;

    /* Working directory */
    char *work_dir;

    /* API settings */
    char *api_url;
    char *api_key;
    int   save_api_key;

    /* Override flags and values */
    int   override_model;
    char *override_model_value;

    int   override_opus;
    char *override_opus_value;

    int   override_sonnet;
    char *override_sonnet_value;

    int   override_haiku;
    char *override_haiku_value;
} AppConfig;

extern AppConfig g_config;

void config_load(void);
void config_save(void);
void config_free(void);

#endif /* CONFIG_H */
