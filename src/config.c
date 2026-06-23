#include "config.h"

#include <errno.h>

#define GROUP "guardian"
#define KEY_WORK "work_minutes"
#define KEY_BREAK "break_seconds"

char *guardian_config_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "guardian", "config", NULL);
}

/* Read one bounded integer, leaving *out untouched if absent or out of range. */
static void load_bounded(GKeyFile *kf, const char *key, int lo, int hi, int *out)
{
    GError *error = NULL;
    int value = g_key_file_get_integer(kf, GROUP, key, &error);
    if (error != NULL) {
        g_error_free(error);
        return;
    }
    if (value >= lo && value <= hi)
        *out = value;
}

GuardianConfig guardian_config_load(void)
{
    GuardianConfig cfg = {
        .work_minutes = GUARDIAN_DEFAULT_WORK_MINUTES,
        .break_seconds = GUARDIAN_DEFAULT_BREAK_SECONDS,
    };

    char *path = guardian_config_path();
    GKeyFile *kf = g_key_file_new();

    if (g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL)) {
        load_bounded(kf, KEY_WORK, GUARDIAN_WORK_MIN, GUARDIAN_WORK_MAX,
                     &cfg.work_minutes);
        load_bounded(kf, KEY_BREAK, GUARDIAN_BREAK_MIN, GUARDIAN_BREAK_MAX,
                     &cfg.break_seconds);
    }

    g_key_file_free(kf);
    g_free(path);
    return cfg;
}

gboolean guardian_config_save(const GuardianConfig *cfg, GError **error)
{
    char *path = guardian_config_path();
    char *dir = g_path_get_dirname(path);
    GKeyFile *kf = NULL;
    gboolean ok = FALSE;

    if (g_mkdir_with_parents(dir, 0755) != 0) {
        g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(errno),
                    "cannot create config directory '%s': %s", dir,
                    g_strerror(errno));
        goto out;
    }

    /* Preserve any comments/extra keys the user may have added by hand. */
    kf = g_key_file_new();
    g_key_file_load_from_file(kf, path, G_KEY_FILE_KEEP_COMMENTS, NULL);
    g_key_file_set_integer(kf, GROUP, KEY_WORK, cfg->work_minutes);
    g_key_file_set_integer(kf, GROUP, KEY_BREAK, cfg->break_seconds);

    ok = g_key_file_save_to_file(kf, path, error);

out:
    if (kf != NULL)
        g_key_file_free(kf);
    g_free(dir);
    g_free(path);
    return ok;
}

gboolean guardian_config_validate(const char *key, int value, GError **error)
{
    int lo, hi;

    if (g_strcmp0(key, KEY_WORK) == 0) {
        lo = GUARDIAN_WORK_MIN;
        hi = GUARDIAN_WORK_MAX;
    } else if (g_strcmp0(key, KEY_BREAK) == 0) {
        lo = GUARDIAN_BREAK_MIN;
        hi = GUARDIAN_BREAK_MAX;
    } else {
        g_set_error(error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
                    "unknown setting '%s'", key);
        return FALSE;
    }

    if (value < lo || value > hi) {
        g_set_error(error, G_OPTION_ERROR, G_OPTION_ERROR_BAD_VALUE,
                    "value must be between %d and %d", lo, hi);
        return FALSE;
    }
    return TRUE;
}

char *guardian_apps_path(void)
{
    return g_build_filename(g_get_user_config_dir(), "guardian", "apps.txt", NULL);
}

gchar **guardian_apps_load(void)
{
    char *path = guardian_apps_path();
    char *contents = NULL;
    gboolean read = g_file_get_contents(path, &contents, NULL, NULL);
    g_free(path);

    if (!read) {
        /* No file yet: default to VS Code. */
        gchar **apps = g_new0(gchar *, 2);
        apps[0] = g_strdup("code");
        return apps;
    }

    /* One process name per line; blank lines and '#' comments are ignored. */
    GPtrArray *list = g_ptr_array_new();
    char **lines = g_strsplit(contents, "\n", -1);
    for (char **line = lines; *line != NULL; line++) {
        char *name = g_strstrip(*line);
        if (name[0] == '\0' || name[0] == '#')
            continue;
        g_ptr_array_add(list, g_strdup(name));
    }
    g_strfreev(lines);
    g_free(contents);

    g_ptr_array_add(list, NULL);
    return (gchar **) g_ptr_array_free(list, FALSE);
}

gboolean guardian_apps_save(gchar *const *apps, GError **error)
{
    char *path = guardian_apps_path();
    char *dir = g_path_get_dirname(path);
    gboolean ok = FALSE;

    if (g_mkdir_with_parents(dir, 0755) != 0) {
        g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(errno),
                    "cannot create config directory '%s': %s", dir,
                    g_strerror(errno));
        goto out;
    }

    GString *text = g_string_new(
        "# Guardian: apps that count as \"coding\".\n"
        "# One process name per line; lines starting with '#' are ignored.\n"
        "# A break only appears when one of these is running.\n"
        "\n");
    for (gchar *const *a = apps; a != NULL && *a != NULL; a++)
        if ((*a)[0] != '\0')
            g_string_append_printf(text, "%s\n", *a);

    ok = g_file_set_contents(path, text->str, -1, error);
    g_string_free(text, TRUE);

out:
    g_free(dir);
    g_free(path);
    return ok;
}
