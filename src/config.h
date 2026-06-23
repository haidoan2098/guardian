/* Guardian configuration: load/save the two settings from a key=value file.
 *
 * Backed by GLib's GKeyFile (no GTK needed), so both the CLI and the break
 * overlay can share it while keeping the CLI featherweight.
 */
#ifndef GUARDIAN_CONFIG_H
#define GUARDIAN_CONFIG_H

#include <glib.h>

/* Defaults follow the Pomodoro technique (25 min work, 5 min break). */
#define GUARDIAN_DEFAULT_WORK_MINUTES 25
#define GUARDIAN_DEFAULT_BREAK_SECONDS 300

/* Sane bounds so a typo can't set an absurd value. */
#define GUARDIAN_WORK_MIN 1
#define GUARDIAN_WORK_MAX 1440 /* 24 hours */
#define GUARDIAN_BREAK_MIN 1
#define GUARDIAN_BREAK_MAX 3600 /* 1 hour */

typedef struct {
    int work_minutes;
    int break_seconds;
} GuardianConfig;

/* Absolute path to the config file (~/.config/guardian/config).
 * Caller owns the result; free with g_free(). */
char *guardian_config_path(void);

/* Load config, falling back to defaults for any missing/invalid key.
 * Never fails: a missing or corrupt file yields the defaults. */
GuardianConfig guardian_config_load(void);

/* Persist config, creating the directory if needed.
 * Returns FALSE and sets @error on failure. */
gboolean guardian_config_save(const GuardianConfig *cfg, GError **error);

/* Validate a value for "work_minutes" or "break_seconds".
 * Returns FALSE and sets @error if the key is unknown or out of range. */
gboolean guardian_config_validate(const char *key, int value, GError **error);

/* Absolute path to the coding-app list (~/.config/guardian/apps.txt).
 * Caller owns the result; free with g_free(). */
char *guardian_apps_path(void);

/* Coding-app allowlist (process names), read from apps.txt. The break only
 * appears when one of these is running; an empty list means "always appear".
 * Defaults to {"code"} when the file is absent. Returns a NULL-terminated
 * array; free with g_strfreev(). */
gchar **guardian_apps_load(void);

/* Persist the coding-app allowlist (preserving the other settings). */
gboolean guardian_apps_save(gchar *const *apps, GError **error);

#endif /* GUARDIAN_CONFIG_H */
