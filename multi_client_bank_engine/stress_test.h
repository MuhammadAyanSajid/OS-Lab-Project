/*
 * Module: Unsafe Mode Race-Condition Stress Test & Basic Logging
 * Owner:  Muhammad Husnain (2024-CS-696)
 * Phase:  1 (50% Milestone)
 */

#ifndef STRESS_TEST_H
#define STRESS_TEST_H

#include "accounts.h"
#include "atm_threads.h"

#define PHASE1_LOG_FILE "phase1_log.txt"

void append_phase1_log(const char *event_type,
                       int account_id,
                       int threads,
                       double initial_bal,
                       double expected_bal,
                       double actual_bal,
                       int race_detected);

void run_race_condition_stress_test(Account *acc,
                                    TransactionType op_type,
                                    int num_threads,
                                    double amount_per_thread);

#endif /* STRESS_TEST_H */
