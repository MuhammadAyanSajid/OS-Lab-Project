/*
 * Module: Multi-Threaded ATM Session Simulation
 * Owner:  Noor-ul-Ain Fatima (2024-CS-677)
 * Phase:  1 (50% Milestone)
 */

#define _DEFAULT_SOURCE

#include "atm_threads.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void *atm_worker_unsafe(void *arg) {
    TransactionTask *task = (TransactionTask *)arg;
    Account *acc = task->target_account;

    // TODO (Phase 2): Wait on counting semaphore (sem_t) to throttle max active ATM terminals
    // TODO (Phase 2): Acquire per-account pthread_mutex_lock(&acc->lock) when Safe Mode is enabled

    double temp = acc->balance;
    task->observed_before = temp;

    usleep((useconds_t)task->delay_us);

    if (task->type == TX_DEPOSIT) {
        acc->balance = temp + task->amount;
        task->written_after = acc->balance;
        task->success = 1;
    } else if (task->type == TX_WITHDRAW) {
        if (temp >= task->amount) {
            acc->balance = temp - task->amount;
            task->written_after = acc->balance;
            task->success = 1;
        } else {
            task->written_after = temp;
            task->success = 0;
        }
    }

    // TODO (Phase 2): Release per-account pthread_mutex_unlock(&acc->lock) in Safe Mode
    // TODO (Phase 2): Implement deadlock-free transfer using ascending account_id lock ordering
    // TODO (Phase 2): Post counting semaphore (sem_post) upon ATM session completion

    return NULL;
}

int run_concurrent_atm_simulation(Account *acc,
                                    int num_deposits,
                                    double deposit_amt,
                                    int num_withdrawals,
                                    double withdraw_amt) {
    if (!acc || num_deposits < 0 || num_withdrawals < 0) {
        return -1;
    }

    int total_threads = num_deposits + num_withdrawals;
    if (total_threads <= 0) {
        printf("[ATM Sim] No ATM threads requested.\n");
        return -1;
    }

    pthread_t *threads = calloc((size_t)total_threads, sizeof(pthread_t));
    TransactionTask *tasks = calloc((size_t)total_threads, sizeof(TransactionTask));
    if (!threads || !tasks) {
        free(threads);
        free(tasks);
        fprintf(stderr, "[Error] Memory allocation failed for ATM simulation.\n");
        return -1;
    }

    double initial_balance = acc->balance;
    printf("\n--- Starting Concurrent ATM Simulation (UNSAFE MODE - No Mutexes) ---\n");
    printf("Target Account : %d (%s)\n", acc->account_id, acc->owner_name);
    printf("Initial Balance: $%.2f\n", initial_balance);
    printf("Spawning %d Deposit thread(s) ($%.2f each) and %d Withdrawal thread(s) ($%.2f each)...\n\n",
           num_deposits, deposit_amt, num_withdrawals, withdraw_amt);

    for (int i = 0; i < total_threads; i++) {
        tasks[i].thread_index = i + 1;
        tasks[i].target_account = acc;
        tasks[i].delay_us = 12000 + (i % 4) * 3000;
        tasks[i].success = 0;

        if (i < num_deposits) {
            tasks[i].type = TX_DEPOSIT;
            tasks[i].amount = deposit_amt;
        } else {
            tasks[i].type = TX_WITHDRAW;
            tasks[i].amount = withdraw_amt;
        }

        if (pthread_create(&threads[i], NULL, atm_worker_unsafe, &tasks[i]) != 0) {
            fprintf(stderr, "[Error] Failed to create ATM thread #%d\n", i + 1);
        }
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

    printf("\nFinal Balance (Unsafe Mode): $%.2f (was $%.2f)\n", acc->balance, initial_balance);

    free(threads);
    free(tasks);
    return 0;
}
