#include "systemd.h"

#include <limits.h>
#include <stdarg.h>
#include <unistd.h>

int run(char **argv, char **capture)
{
    GError *error = NULL;
    gint wait_status = 0;
    GSpawnFlags flags = G_SPAWN_SEARCH_PATH;
    if (capture == NULL)
        flags |= G_SPAWN_CHILD_INHERITS_STDOUT | G_SPAWN_CHILD_INHERITS_STDERR;

    gboolean ok = g_spawn_sync(NULL, argv, NULL, flags, NULL, NULL,
                               capture, NULL, &wait_status, &error);
    if (!ok) {
        g_printerr("guardian: failed to run %s: %s\n", argv[0], error->message);
        g_error_free(error);
        return -1;
    }
    return g_spawn_check_wait_status(wait_status, NULL) ? 0 : 1;
}

int systemctl_user(const char *first, ...)
{
    GPtrArray *argv = g_ptr_array_new();
    g_ptr_array_add(argv, "systemctl");
    g_ptr_array_add(argv, "--user");

    va_list ap;
    va_start(ap, first);
    for (const char *a = first; a != NULL; a = va_arg(ap, const char *))
        g_ptr_array_add(argv, (gpointer) a);
    va_end(ap);
    g_ptr_array_add(argv, NULL);

    int rc = run((char **) argv->pdata, NULL);
    g_ptr_array_free(argv, TRUE);
    return rc;
}

gboolean timer_is_active(void)
{
    char *argv[] = {"systemctl", "--user", "is-active", "--quiet", TIMER_UNIT, NULL};
    return run(argv, NULL) == 0;
}

char *self_dir(void)
{
    char buf[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n < 0)
        return NULL;
    buf[n] = '\0';
    return g_path_get_dirname(buf);
}

gboolean write_units(const GuardianConfig *cfg)
{
    char *unit_dir = g_build_filename(g_get_user_config_dir(), "systemd", "user", NULL);
    char *dir = self_dir();
    gboolean ok = FALSE;

    if (dir == NULL) {
        g_printerr("guardian: cannot locate own path\n");
        goto out;
    }
    if (g_mkdir_with_parents(unit_dir, 0755) != 0) {
        g_printerr("guardian: cannot create %s\n", unit_dir);
        goto out;
    }

    char *break_bin = g_build_filename(dir, "guardian-break", NULL);
    char *service = g_strdup_printf(
        "[Unit]\n"
        "Description=Guardian break reminder\n"
        "After=graphical-session.target\n"
        "PartOf=graphical-session.target\n"
        "\n"
        "[Service]\n"
        "Type=oneshot\n"
        "ExecStart=%s\n",
        break_bin);
    char *timer = g_strdup_printf(
        "[Unit]\n"
        "Description=Guardian break timer\n"
        "\n"
        "[Timer]\n"
        "OnActiveSec=%dmin\n"
        "OnUnitInactiveSec=%dmin\n"
        "AccuracySec=1s\n"
        "\n"
        "[Install]\n"
        "WantedBy=timers.target\n",
        cfg->work_minutes, cfg->work_minutes);

    char *service_path = g_build_filename(unit_dir, SERVICE_UNIT, NULL);
    char *timer_path   = g_build_filename(unit_dir, TIMER_UNIT,   NULL);

    GError *error = NULL;
    ok = g_file_set_contents(service_path, service, -1, &error) &&
         g_file_set_contents(timer_path,   timer,   -1, &error);
    if (!ok) {
        g_printerr("guardian: cannot write units: %s\n", error->message);
        g_error_free(error);
    }

    g_free(break_bin);
    g_free(service);
    g_free(timer);
    g_free(service_path);
    g_free(timer_path);
out:
    g_free(dir);
    g_free(unit_dir);
    return ok;
}
