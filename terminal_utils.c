#include "terminal_utils.h"

#include <glib.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Check whether a file path is executable using access(2). */
static int is_executable(const char *path)
{
    return (path && path[0] != '\0' && access(path, X_OK) == 0);
}

/*
 * find_terminal_executable:
 *   1. Check $TERMINAL env var; if set and executable, return it.
 *   2. Search for each candidate name via g_find_program_in_path (PATH search).
 *   3. Return NULL if nothing found.
 *
 * Caller must g_free() the returned string.
 */
char *find_terminal_executable(void)
{
    /* Check $TERMINAL first */
    const char *env_term = getenv("TERMINAL");
    if (env_term && env_term[0] != '\0') {
        /* If it looks like an absolute path, verify directly */
        if (env_term[0] == '/') {
            if (is_executable(env_term))
                return g_strdup(env_term);
        } else {
            /* Treat it as a program name and search PATH */
            char *found = g_find_program_in_path(env_term);
            if (found)
                return found;  /* already g_strdup'd by glib */
        }
    }

    /* Ordered fallback list (matches Qt6 source order) */
    static const char * const candidates[] = {
        "xterm",
        "alacritty",
        "kitty",
        "gnome-terminal",
        "konsole",
        "xfce4-terminal",
        "lxterminal",
        "x-terminal-emulator",
        NULL
    };

    for (int i = 0; candidates[i]; i++) {
        char *found = g_find_program_in_path(candidates[i]);
        if (found)
            return found;
    }

    return NULL;
}
