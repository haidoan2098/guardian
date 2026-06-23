#ifndef GUARDIAN_SYSTEMD_H
#define GUARDIAN_SYSTEMD_H

#include <glib.h>
#include "config.h"

#define TIMER_UNIT   "guardian.timer"
#define SERVICE_UNIT "guardian.service"

/* Run argv synchronously. Returns exit status (0 = ok, -1 = spawn failed).
 * If @capture is non-NULL, stdout is returned there (caller frees);
 * otherwise the child inherits our stdout/stderr. */
int run(char **argv, char **capture);

/* systemctl --user <args...>; variadic list must end with NULL. */
int systemctl_user(const char *first, ...);

/* Returns TRUE if guardian.timer is currently active. */
gboolean timer_is_active(void);

/* Directory containing this executable (caller frees). */
char *self_dir(void);

/* Write guardian.service + guardian.timer reflecting @cfg.
 * Returns FALSE and prints on failure. */
gboolean write_units(const GuardianConfig *cfg);

#endif /* GUARDIAN_SYSTEMD_H */
