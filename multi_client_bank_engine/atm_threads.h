#ifndef ATM_THREADS_H
#define ATM_THREADS_H

#include "accounts.h"
#include "audit_ipc.h"
#include <pthread.h>
#include <semaphore.h>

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
    int safe_mode;
    int success;
    double observed_before;
    double written_after;
    sem_t *atm_slot_sem;
    pthread_mutex_t *console_lock;
    AuditLogManager *audit_mgr;
} TransactionTask;

typedef struct {
    int thread_index;
    Account *from_account;
    Account *to_account;
    double amount;
    int safe_mode;
    int success;
    int first_locked_id;
    int second_locked_id;
    sem_t *atm_slot_sem;
    pthread_mutex_t *console_lock;
    AuditLogManager *audit_mgr;
} TransferTask;

void *atm_worker(void *arg);
void *transfer_worker(void *arg);

int run_concurrent_atm_simulation(Account *acc,
                                    int num_deposits,
                                    double deposit_amt,
                                    int num_withdrawals,
                                    double withdraw_amt,
                                    int safe_mode,
                                    int max_atm_slots,
                                    AuditLogManager *audit_mgr);

int run_bidirectional_transfer_simulation(Account *acc_a,
                                          Account *acc_b,
                                          int num_a_to_b,
                                          double amt_a_to_b,
                                          int num_b_to_a,
                                          double amt_b_to_a,
                                          int safe_mode,
                                          int max_atm_slots,
                                          AuditLogManager *audit_mgr);

#endif /* ATM_THREADS_H */
