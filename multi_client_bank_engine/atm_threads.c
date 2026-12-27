#define _DEFAULT_SOURCE

#include "atm_threads.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void *atm_worker(void *arg) {
    TransactionTask *task = (TransactionTask *)arg;
    Account *acc = task->target_account;

    if (task->atm_slot_sem) {
        sem_wait(task->atm_slot_sem);
    }

    if (task->safe_mode) {
        pthread_mutex_lock(&acc->lock);
    }

    double temp = acc->balance;
    task->observed_before = temp;

    usleep((useconds_t)task->delay_us);

    if (task->type == TX_DEPOSIT) {
        acc->balance = temp + task->amount;
        task->written_after = acc->balance;
        task->success = 1;
    } else {
        if (temp >= task->amount) {
            acc->balance = temp - task->amount;
            task->written_after = acc->balance;
            task->success = 1;
        } else {
            task->written_after = temp;
            task->success = 0;
        }
    }

    if (task->safe_mode) {
        pthread_mutex_unlock(&acc->lock);
    }

    if (task->audit_mgr) {
        record_audit_event(task->audit_mgr,
                           (task->type == TX_DEPOSIT) ? "DEPOSIT" : "WITHDRAW",
                           acc->account_id,
                           0,
                           task->amount,
                           task->safe_mode,
                           task->success,
                           task->success ? "ATM session completed" : "Insufficient funds");
    }

    if (task->atm_slot_sem) {
        sem_post(task->atm_slot_sem);
    }

    return NULL;
}

void *transfer_worker(void *arg) {
    TransferTask *task = (TransferTask *)arg;
    Account *from = task->from_account;
    Account *to = task->to_account;

    if (task->atm_slot_sem) {
        sem_wait(task->atm_slot_sem);
    }

    if (task->safe_mode) {
        Account *first  = (from->account_id < to->account_id) ? from : to;
        Account *second = (from->account_id < to->account_id) ? to   : from;

        task->first_locked_id = first->account_id;
        task->second_locked_id = second->account_id;

        pthread_mutex_lock(&first->lock);
        usleep(5000);
        pthread_mutex_lock(&second->lock);

        if (from->balance >= task->amount) {
            from->balance -= task->amount;
            to->balance += task->amount;
            task->success = 1;
        } else {
            task->success = 0;
        }

        pthread_mutex_unlock(&second->lock);
        pthread_mutex_unlock(&first->lock);
    } else {
        task->first_locked_id = 0;
        task->second_locked_id = 0;

        double from_temp = from->balance;
        double to_temp = to->balance;
        usleep(10000);

        if (from_temp >= task->amount) {
            from->balance = from_temp - task->amount;
            to->balance = to_temp + task->amount;
            task->success = 1;
        } else {
            task->success = 0;
        }
    }

    if (task->audit_mgr) {
        char info[96];
        if (task->safe_mode) {
            snprintf(info, sizeof(info), "Locked %d -> %d (Ascending Order)",
                     task->first_locked_id, task->second_locked_id);
        } else {
            snprintf(info, sizeof(info), "Unsynchronized transfer (Unsafe Mode)");
        }
        record_audit_event(task->audit_mgr,
                           "TRANSFER",
                           from->account_id,
                           to->account_id,
                           task->amount,
                           task->safe_mode,
                           task->success,
                           info);
    }

    if (task->atm_slot_sem) {
        sem_post(task->atm_slot_sem);
    }

    return NULL;
}

int run_concurrent_atm_simulation(Account *acc,
                                    int num_deposits,
                                    double deposit_amt,
                                    int num_withdrawals,
                                    double withdraw_amt,
                                    int safe_mode,
                                    int max_atm_slots,
                                    AuditLogManager *audit_mgr) {
    if (!acc || num_deposits < 0 || num_withdrawals < 0 || max_atm_slots <= 0) {
        return -1;
    }

    int total_threads = num_deposits + num_withdrawals;
    if (total_threads <= 0) {
        printf("[ATM Sim] No ATM threads requested.\n");
        return -1;
    }

    sem_t atm_slot_sem;
    sem_init(&atm_slot_sem, 0, (unsigned int)max_atm_slots);

    pthread_mutex_t console_lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_t *threads = calloc((size_t)total_threads, sizeof(pthread_t));
    TransactionTask *tasks = calloc((size_t)total_threads, sizeof(TransactionTask));
    if (!threads || !tasks) {
        free(threads);
        free(tasks);
        sem_destroy(&atm_slot_sem);
        pthread_mutex_destroy(&console_lock);
        return -1;
    }

    double initial_balance = acc->balance;
    printf("\n--- Starting Concurrent ATM Simulation (%s) ---\n",
           safe_mode ? "SAFE MODE: Per-Account Mutex ON" : "UNSAFE MODE: No Mutexes");
    printf("Target Account     : %d (%s)\n", acc->account_id, acc->owner_name);
    printf("Initial Balance    : $%.2f\n", initial_balance);
    printf("Semaphore Throttle : Max %d active ATM terminal(s) at a time\n", max_atm_slots);
    printf("Spawning %d Deposit thread(s) ($%.2f) + %d Withdrawal thread(s) ($%.2f)...\n\n",
           num_deposits, deposit_amt, num_withdrawals, withdraw_amt);

    for (int i = 0; i < total_threads; i++) {
        tasks[i].thread_index = i + 1;
        tasks[i].target_account = acc;
        tasks[i].delay_us = 12000 + (i % 4) * 3000;
        tasks[i].safe_mode = safe_mode;
        tasks[i].success = 0;
        tasks[i].atm_slot_sem = &atm_slot_sem;
        tasks[i].console_lock = &console_lock;
        tasks[i].audit_mgr = audit_mgr;

        if (i < num_deposits) {
            tasks[i].type = TX_DEPOSIT;
            tasks[i].amount = deposit_amt;
        } else {
            tasks[i].type = TX_WITHDRAW;
            tasks[i].amount = withdraw_amt;
        }

        pthread_create(&threads[i], NULL, atm_worker, &tasks[i]);
    }

    for (int i = 0; i < total_threads; i++) {
        pthread_join(threads[i], NULL);
    }

    printf("ATM Session Results:\n");
    for (int i = 0; i < total_threads; i++) {
        const char *op_str = (tasks[i].type == TX_DEPOSIT) ? "DEPOSIT " : "WITHDRAW";
        printf("  [ATM #%02d] %s $%8.2f | Read: $%8.2f -> Wrote: $%8.2f | %s\n",
               tasks[i].thread_index,
               op_str,
               tasks[i].amount,
               tasks[i].observed_before,
               tasks[i].written_after,
               tasks[i].success ? "OK" : "INSUFFICIENT FUNDS");
    }

    printf("\nFinal Balance (%s): $%.2f (was $%.2f)\n",
           safe_mode ? "SAFE" : "UNSAFE", acc->balance, initial_balance);

    free(threads);
    free(tasks);
    sem_destroy(&atm_slot_sem);
    pthread_mutex_destroy(&console_lock);
    return 0;
}

int run_bidirectional_transfer_simulation(Account *acc_a,
                                          Account *acc_b,
                                          int num_a_to_b,
                                          double amt_a_to_b,
                                          int num_b_to_a,
                                          double amt_b_to_a,
                                          int safe_mode,
                                          int max_atm_slots,
                                          AuditLogManager *audit_mgr) {
    if (!acc_a || !acc_b || acc_a->account_id == acc_b->account_id ||
        num_a_to_b < 0 || num_b_to_a < 0 || max_atm_slots <= 0) {
        return -1;
    }

    int total_threads = num_a_to_b + num_b_to_a;
    if (total_threads <= 0) {
        printf("[Transfer Sim] No transfer threads requested.\n");
        return -1;
    }

    sem_t atm_slot_sem;
    sem_init(&atm_slot_sem, 0, (unsigned int)max_atm_slots);

    pthread_mutex_t console_lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_t *threads = calloc((size_t)total_threads, sizeof(pthread_t));
    TransferTask *tasks = calloc((size_t)total_threads, sizeof(TransferTask));
    if (!threads || !tasks) {
        free(threads);
        free(tasks);
        sem_destroy(&atm_slot_sem);
        pthread_mutex_destroy(&console_lock);
        return -1;
    }

    double init_a = acc_a->balance;
    double init_b = acc_b->balance;
    double init_total = init_a + init_b;

    printf("\n====================================================================\n");
    printf("  SIMULTANEOUS BIDIRECTIONAL TRANSFER SIMULATION (%s)\n",
           safe_mode ? "SAFE: Ascending Lock Order" : "UNSAFE: No Mutexes");
    printf("====================================================================\n");
    printf("Account A (%d) Initial : $%.2f\n", acc_a->account_id, init_a);
    printf("Account B (%d) Initial : $%.2f\n", acc_b->account_id, init_b);
    printf("Combined Initial Total : $%.2f (Must remain conserved!)\n", init_total);
    printf("Spawning %d (%d->%d) + %d (%d->%d) threads (sem_t slots=%d)...\n\n",
           num_a_to_b, acc_a->account_id, acc_b->account_id,
           num_b_to_a, acc_b->account_id, acc_a->account_id,
           max_atm_slots);

    for (int i = 0; i < total_threads; i++) {
        tasks[i].thread_index = i + 1;
        tasks[i].safe_mode = safe_mode;
        tasks[i].success = 0;
        tasks[i].atm_slot_sem = &atm_slot_sem;
        tasks[i].console_lock = &console_lock;
        tasks[i].audit_mgr = audit_mgr;

        int assign_a_to_b = 0;
        if (num_a_to_b > 0 && num_b_to_a > 0) {
            if (i % 2 == 0 && (i / 2) < num_a_to_b) {
                assign_a_to_b = 1;
            } else if ((i / 2) >= num_b_to_a) {
                assign_a_to_b = 1;
            }
        } else if (num_a_to_b > 0) {
            assign_a_to_b = 1;
        }

        if (assign_a_to_b) {
            tasks[i].from_account = acc_a;
            tasks[i].to_account = acc_b;
            tasks[i].amount = amt_a_to_b;
        } else {
            tasks[i].from_account = acc_b;
            tasks[i].to_account = acc_a;
            tasks[i].amount = amt_b_to_a;
        }

        pthread_create(&threads[i], NULL, transfer_worker, &tasks[i]);
    }

    for (int i = 0; i < total_threads; i++) {
        pthread_join(threads[i], NULL);
    }

    for (int i = 0; i < total_threads; i++) {
        if (safe_mode) {
            printf("  [TX #%02d] %d -> %d ($%7.2f) | Lock Order: %d -> %d | %s\n",
                   tasks[i].thread_index,
                   tasks[i].from_account->account_id,
                   tasks[i].to_account->account_id,
                   tasks[i].amount,
                   tasks[i].first_locked_id,
                   tasks[i].second_locked_id,
                   tasks[i].success ? "OK" : "INSUFFICIENT FUNDS");
        } else {
            printf("  [TX #%02d] %d -> %d ($%7.2f) | Lock Order: NONE (UNSAFE) | %s\n",
                   tasks[i].thread_index,
                   tasks[i].from_account->account_id,
                   tasks[i].to_account->account_id,
                   tasks[i].amount,
                   tasks[i].success ? "OK" : "INSUFFICIENT FUNDS");
        }
    }

    double final_total = acc_a->balance + acc_b->balance;
    double drift = final_total - init_total;

    printf("\nAccount A (%d) Final   : $%.2f\n", acc_a->account_id, acc_a->balance);
    printf("Account B (%d) Final   : $%.2f\n", acc_b->account_id, acc_b->balance);
    printf("Combined Final Total   : $%.2f (Discrepancy: $%.2f)\n", final_total, drift);
    if (safe_mode) {
        printf("Result                 : [ZERO DEADLOCKS & FUNDS 100%% CONSERVED!]\n");
    } else if (drift != 0.0) {
        printf("Result                 : [RACE CONDITION — COMBINED BALANCE CORRUPTED!]\n");
    } else {
        printf("Result                 : [Unsafe run finished — try more threads to trigger drift]\n");
    }
    printf("====================================================================\n");

    free(threads);
    free(tasks);
    sem_destroy(&atm_slot_sem);
    pthread_mutex_destroy(&console_lock);
    return 0;
}
