#ifndef STRESS_TEST_H
#define STRESS_TEST_H

#include "accounts.h"
#include "atm_threads.h"
#include "audit_ipc.h"

void append_stress_log(const char *event_type,
                       int account_id,
                       int threads,
                       int safe_mode,
                       double initial_bal,
                       double expected_bal,
                       double actual_bal,
                       int race_detected);

void run_race_condition_stress_test(Account *acc,
                                    TransactionType op_type,
                                    int num_threads,
                                    double amount_per_thread,
                                    int safe_mode,
                                    int max_atm_slots,
                                    AuditLogManager *audit_mgr);

#endif /* STRESS_TEST_H */
