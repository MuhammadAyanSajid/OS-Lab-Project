/*
 * Module: Multi-Threaded ATM Session Simulation
 * Owner:  Noor-ul-Ain Fatima (2024-CS-677)
 * Phase:  1 (50% Milestone)
 */

#ifndef ATM_THREADS_H
#define ATM_THREADS_H

#include "accounts.h"

typedef enum {
    TX_DEPOSIT = 1,
    TX_WITHDRAW = 2
} TransactionType;

typedef struct {
    int thread_index;
    Account *target_account;
    TransactionType type;
    double amount;
    int delay_us;
    int success;
    double observed_before;
    double written_after;
} TransactionTask;

void *atm_worker_unsafe(void *arg);
int run_concurrent_atm_simulation(Account *acc,
                                    int num_deposits,
                                    double deposit_amt,
                                    int num_withdrawals,
                                    double withdraw_amt);

#endif /* ATM_THREADS_H */
