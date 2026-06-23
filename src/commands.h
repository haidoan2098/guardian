#ifndef GUARDIAN_COMMANDS_H
#define GUARDIAN_COMMANDS_H

#include <glib.h>

int  cmd_setup(void);
int  cmd_status(void);
int  cmd_start(void);
int  cmd_stop(void);
int  cmd_restart(void);
int  cmd_preview(void);
void cmd_help(void);

#endif /* GUARDIAN_COMMANDS_H */
