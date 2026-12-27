#ifndef CLI_H
#define CLI_H

#include "accounts.h"
#include "audit_ipc.h"

void run_cli_loop(BankDatabase *db, AuditLogManager *audit_mgr);

#endif /* CLI_H */
