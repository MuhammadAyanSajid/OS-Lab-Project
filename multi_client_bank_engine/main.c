/*
 * Module: Application Entry Point
 * Owner:  Muhammad Sultan (2024-CS-667)
 * Phase:  1 (50% Milestone)
 */

#include "accounts.h"
#include "cli.h"

int main(void) {
    BankDatabase db;
    init_database(&db);
    run_cli_loop(&db);
    destroy_database(&db);
    return 0;
}
