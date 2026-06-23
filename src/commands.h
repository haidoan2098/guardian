#ifndef GUARDIAN_COMMANDS_H
#define GUARDIAN_COMMANDS_H

#include <glib.h>

/* Interactive first-time configuration: shows method suggestions, prompts for
 * work interval, break length, and coding app, then optionally starts the timer. */
int cmd_setup(void);

/* Print current config (work/break/app), timer state, and config file paths. */
int cmd_status(void);

/* Write systemd unit files and enable the break timer. Creates apps.txt with
 * hints if it does not already exist. */
int cmd_start(void);

/* Disable and stop the break timer. */
int cmd_stop(void);

/* Reload config from disk and restart the running timer. No-op if stopped. */
int cmd_restart(void);

/* Launch guardian-break immediately, bypassing the coding-app check. */
int cmd_preview(void);

/* Print the command reference to stdout. */
void cmd_help(void);

#endif /* GUARDIAN_COMMANDS_H */
