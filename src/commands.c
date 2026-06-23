#include "commands.h"
#include "config.h"
#include "systemd.h"

#include <stdio.h>
#include <stdlib.h>

/* ---- data tables -------------------------------------------------------- */

typedef struct {
    const char *label;
    int         work;  /* minutes */
    int         brk;   /* seconds */
    const char *note;
} Preset;

static const Preset PRESETS[] = {
    {"Pomodoro",        25, 300, "focus technique"},
    {"Eyes (20-20-20)", 20,  20, "reduce eye strain"},
    {"Move",            30, 120, "break up sitting"},
};

typedef struct { const char *label; const char *proc; } KnownApp;

static const KnownApp KNOWN_APPS[] = {
    {"VS Code",  "code"},
    {"Cursor",   "cursor"},
    {"VSCodium", "codium"},
    {"Zed",      "zed"},
    {"Neovim",   "nvim"},
    {"Vim",      "vim"},
    {"Emacs",    "emacs"},
    {"Sublime",  "subl"},
};

/* ---- private helpers ---------------------------------------------------- */

static long prompt_long(const char *label, long def, long lo, long hi)
{
    char buf[64];
    for (;;) {
        g_print("%s: ", label);
        if (fgets(buf, sizeof buf, stdin) == NULL) {
            g_print("\n");
            return def;
        }
        g_strstrip(buf);
        if (buf[0] == '\0')
            return def;
        char *end = NULL;
        long value = strtol(buf, &end, 10);
        if (end != buf && *end == '\0' && value >= lo && value <= hi)
            return value;
        g_printerr("  Please enter a number between %ld and %ld.\n", lo, hi);
    }
}

static void print_duration(const char *label, int seconds)
{
    if (seconds >= 60 && seconds % 60 == 0)
        g_print("%s%d min\n", label, seconds / 60);
    else if (seconds >= 60)
        g_print("%s%d min %d s\n", label, seconds / 60, seconds % 60);
    else
        g_print("%s%d s\n", label, seconds);
}

static gboolean proc_running(const char *name)
{
    char *argv[] = {"pgrep", "-x", (char *) name, NULL};
    char *out = NULL;
    gboolean ok = run(argv, &out) == 0;
    g_free(out);
    return ok;
}

static void write_apps_with_hints(const char *chosen)
{
    char *path = guardian_apps_path();
    char *dir  = g_path_get_dirname(path);
    if (g_mkdir_with_parents(dir, 0755) != 0)
        goto out;

    GString *text = g_string_new(
        "# Guardian: coding apps that enable breaks.\n"
        "# One process name per line. Lines starting with '#' are ignored.\n"
        "# Remove '#' to enable an app; add '#' to disable it.\n"
        "#\n");
    for (size_t i = 0; i < G_N_ELEMENTS(KNOWN_APPS); i++)
        g_string_append_printf(text, "#   %-10s -> %s\n",
                               KNOWN_APPS[i].label, KNOWN_APPS[i].proc);
    g_string_append_printf(text, "\n%s\n", chosen);

    g_file_set_contents(path, text->str, -1, NULL);
    g_string_free(text, TRUE);
out:
    g_free(dir);
    g_free(path);
}

static char *prompt_app(void)
{
    g_print("  Coding app to monitor:\n\n");
    for (size_t i = 0; i < G_N_ELEMENTS(KNOWN_APPS); i++) {
        gboolean running = proc_running(KNOWN_APPS[i].proc);
        g_print("    %zu  %-10s (%s)%s\n",
                i + 1, KNOWN_APPS[i].label, KNOWN_APPS[i].proc,
                running ? "  [running]" : "");
    }
    g_print("    %zu  Other\n", G_N_ELEMENTS(KNOWN_APPS) + 1);
    g_print("\n  Choice (press Enter for VS Code): ");

    char buf[64];
    if (fgets(buf, sizeof buf, stdin) == NULL || g_strstrip(buf)[0] == '\0')
        return g_strdup("code");

    char *end = NULL;
    long choice = strtol(buf, &end, 10);
    if (end != buf && *end == '\0') {
        if (choice >= 1 && choice <= (long) G_N_ELEMENTS(KNOWN_APPS))
            return g_strdup(KNOWN_APPS[choice - 1].proc);
        g_print("  Process name: ");
        if (fgets(buf, sizeof buf, stdin) != NULL && g_strstrip(buf)[0] != '\0')
            return g_strdup(buf);
        return g_strdup("code");
    }

    return g_strdup(buf);
}

/* ---- commands ----------------------------------------------------------- */

int cmd_setup(void)
{
    GuardianConfig cfg = guardian_config_load();

    g_print("\n  Guardian setup\n");
    g_print("  ======================================================\n");
    g_print("  Suggested methods (for reference):\n\n");

    for (size_t i = 0; i < G_N_ELEMENTS(PRESETS); i++) {
        char timing[32];
        if (PRESETS[i].brk >= 60)
            g_snprintf(timing, sizeof timing, "%d min / %d min",
                       PRESETS[i].work, PRESETS[i].brk / 60);
        else
            g_snprintf(timing, sizeof timing, "%d min / %d sec",
                       PRESETS[i].work, PRESETS[i].brk);
        g_print("    %-16s %-16s %s%s\n",
                PRESETS[i].label, timing, PRESETS[i].note,
                i == 0 ? "  (default)" : "");
    }

    g_print("\n  Enter your values (press Enter to keep default):\n\n");
    cfg.work_minutes  = (int) prompt_long("  Work interval (minutes)",
                                          cfg.work_minutes,
                                          GUARDIAN_WORK_MIN, GUARDIAN_WORK_MAX);
    cfg.break_seconds = (int) prompt_long("  Break length (seconds)",
                                          cfg.break_seconds,
                                          GUARDIAN_BREAK_MIN, GUARDIAN_BREAK_MAX);

    g_print("\n");
    char *chosen_app = prompt_app();

    GError *error = NULL;
    if (!guardian_config_save(&cfg, &error)) {
        g_printerr("guardian: %s\n", error->message);
        g_error_free(error);
        g_free(chosen_app);
        return 1;
    }
    write_apps_with_hints(chosen_app);

    g_print("\n  ------------------------------------------------------\n");
    g_print("  Saved   work interval : %d min\n", cfg.work_minutes);
    print_duration("          break length  : ", cfg.break_seconds);
    g_print("          coding app    : %s\n", chosen_app);
    g_free(chosen_app);
    g_print("\n");

    char buf[16];
    g_print("  Start Guardian now? [Y/n]: ");
    if (fgets(buf, sizeof buf, stdin) != NULL) {
        g_strstrip(buf);
        if (buf[0] == '\0' || buf[0] == 'y' || buf[0] == 'Y') {
            g_print("\n");
            return cmd_start();
        }
    }
    g_print("\n  Run 'guardian start' when you're ready.\n");
    return 0;
}

int cmd_status(void)
{
    GuardianConfig cfg = guardian_config_load();
    gboolean active = timer_is_active();

    g_print("Guardian\n");
    g_print("  Work interval : %d min\n", cfg.work_minutes);
    print_duration("  Break length  : ", cfg.break_seconds);

    gchar **apps = guardian_apps_load();
    gboolean any_app = FALSE;
    for (gchar **a = apps; a != NULL && *a != NULL; a++) {
        if ((*a)[0] == '\0')
            continue;
        char *pg_argv[] = {"pgrep", "-x", *a, NULL};
        char *pg_out = NULL;
        gboolean running = run(pg_argv, &pg_out) == 0;
        g_free(pg_out);
        g_print("  Active when   : %s  %s\n", *a,
                running ? "[running]" : "[not running]");
        any_app = TRUE;
    }
    if (!any_app)
        g_print("  Active when   : always (no app filter)\n");
    g_strfreev(apps);

    if (active) {
        char *out = NULL;
        char *lt_argv[] = {"systemctl", "--user", "list-timers",
                           "--no-pager", "--no-legend", TIMER_UNIT, NULL};
        const char *left = NULL;
        if (run(lt_argv, &out) == 0 && out != NULL) {
            char **tokens = g_strsplit_set(out, " \t\n", -1);
            int idx = 0;
            for (char **t = tokens; *t != NULL; t++) {
                if ((*t)[0] == '\0') continue;
                if (idx == 4) { left = *t; break; }
                idx++;
            }
            g_print("  Timer         : running  (next break in %s)\n",
                    left ? left : "?");
            g_strfreev(tokens);
        } else {
            g_print("  Timer         : running\n");
        }
        g_free(out);
    } else {
        g_print("  Timer         : stopped\n");
    }

    char *config_path = guardian_config_path();
    char *apps_path   = guardian_apps_path();
    g_print("  Config        : %s\n", config_path);
    g_print("  Apps list     : %s\n", apps_path);
    g_free(config_path);
    g_free(apps_path);
    return 0;
}

int cmd_start(void)
{
    GuardianConfig cfg = guardian_config_load();
    if (!write_units(&cfg))
        return 1;

    char *apps_path = guardian_apps_path();
    if (!g_file_test(apps_path, G_FILE_TEST_EXISTS))
        write_apps_with_hints("code");
    g_free(apps_path);

    if (systemctl_user("daemon-reload", NULL) != 0)
        return 1;
    systemctl_user("import-environment", "WAYLAND_DISPLAY", "DISPLAY",
                   "XDG_RUNTIME_DIR", NULL);
    if (systemctl_user("enable", "--now", TIMER_UNIT, NULL) != 0)
        return 1;
    g_print("Guardian started - a break every %d min.\n", cfg.work_minutes);
    return 0;
}

int cmd_stop(void)
{
    if (systemctl_user("disable", "--now", TIMER_UNIT, NULL) != 0)
        return 1;
    g_print("Guardian stopped.\n");
    return 0;
}

int cmd_restart(void)
{
    if (!timer_is_active()) {
        g_print("Guardian is not running. Use 'guardian start'.\n");
        return 0;
    }
    GuardianConfig cfg = guardian_config_load();
    if (!write_units(&cfg))
        return 1;
    systemctl_user("daemon-reload", NULL);
    if (systemctl_user("restart", TIMER_UNIT, NULL) != 0)
        return 1;
    g_print("Guardian restarted.\n");
    return 0;
}

int cmd_preview(void)
{
    char *dir = self_dir();
    if (dir == NULL) {
        g_printerr("guardian: cannot locate guardian-break\n");
        return 1;
    }
    char *bin = g_build_filename(dir, "guardian-break", NULL);
    char *argv[] = {bin, NULL};
    g_setenv("GUARDIAN_PREVIEW", "1", TRUE);
    int rc = run(argv, NULL);
    g_free(bin);
    g_free(dir);
    return rc;
}

void cmd_help(void)
{
    g_print(
        "guardian - minimalist break reminder\n"
        "\n"
        "Usage:\n"
        "  guardian setup      interactive first-time configuration\n"
        "  guardian status     show config, timer state, and active apps\n"
        "  guardian start      enable the break timer\n"
        "  guardian stop       disable the break timer\n"
        "  guardian restart    reload config and restart the timer\n"
        "  guardian preview    show the break overlay right now\n"
        "  guardian help       show this help\n"
        "\n"
        "Config file: ~/.config/guardian/config\n"
        "Apps list  : ~/.config/guardian/apps.txt\n"
        "\n"
        "Edit config or apps.txt by hand, then run 'guardian restart'.\n");
}
