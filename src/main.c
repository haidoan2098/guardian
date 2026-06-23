#include "commands.h"

int main(int argc, char **argv)
{
    if (argc < 2) {
        cmd_help();
        return 0;
    }

    const char *cmd = argv[1];
    if (g_strcmp0(cmd, "setup")   == 0) return cmd_setup();
    if (g_strcmp0(cmd, "status")  == 0) return cmd_status();
    if (g_strcmp0(cmd, "start")   == 0) return cmd_start();
    if (g_strcmp0(cmd, "stop")    == 0) return cmd_stop();
    if (g_strcmp0(cmd, "restart") == 0) return cmd_restart();
    if (g_strcmp0(cmd, "preview") == 0) return cmd_preview();
    if (g_strcmp0(cmd, "help")    == 0 ||
        g_strcmp0(cmd, "-h")      == 0 ||
        g_strcmp0(cmd, "--help")  == 0) {
        cmd_help();
        return 0;
    }

    g_printerr("guardian: unknown command '%s'\n\n", cmd);
    cmd_help();
    return 2;
}
