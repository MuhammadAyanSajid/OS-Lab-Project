#include "accounts.h"
#include "audit_ipc.h"
#include "cli.h"

int main(void) {
    BankDatabase db;
    AuditLogManager audit_mgr;

    init_database(&db);
    init_audit_manager(&audit_mgr);

    run_cli_loop(&db, &audit_mgr);

    destroy_audit_manager(&audit_mgr);
    destroy_database(&db);
    return 0;
}
