/*
 * Module: Unsafe Mode Race-Condition Stress Test & Basic Logging
 * Owner:  Muhammad Husnain (2024-CS-696)
 * Phase:  1 (50% Milestone)
 */

#include "stress_test.h"
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

void append_phase1_log(const char *event_type,
                       int account_id,
                       int threads,
                       double initial_bal,
                       double expected_bal,
                       double actual_bal,
                       int race_detected) {
    // TODO (Phase 2): Replace direct file logging with fork() + pipe() End-of-Day audit generator
    FILE *fp = fopen(PHASE1_LOG_FILE, "a");
    if (!fp) {
        perror("[Warning] Could not open phase1_log.txt");
        return;
    }

    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char timestamp[32] = "UNKNOWN_TIME";
    if (tm_info) {
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);
    }

    fprintf(fp,
            "[%s] %s | AccID=%d | Threads=%d | Initial=%.2f | Expected=%.2f | Actual=%.2f | RaceCondition=%s\n",
            timestamp,
            event_type,
            account_id,
            threads,
            initial_bal,
            expected_bal,
            actual_bal,
            race_detected ? "YES (LOST UPDATE)" : "NO");

    fclose(fp);
}

void run_race_condition_stress_test(Account *acc,
                                    TransactionType op_type,
                                    int num_threads,
                                    double amount_per_thread) {
    if (!acc || num_threads <= 0 || amount_per_thread <= 0.0) {
        printf("[Stress Test] Invalid parameters.\n");
        return;
    }

    pthread_t *threads = calloc((size_t)num_threads, sizeof(pthread_t));
    TransactionTask *tasks = calloc((size_t)num_threads, sizeof(TransactionTask));
    if (!threads || !tasks) {
        free(threads);
        free(tasks);
        fprintf(stderr, "[Error] Memory allocation failed for stress test.\n");
        return;
    }

    double initial_balance = acc->balance;
    double expected_balance = initial_balance;

    if (op_type == TX_DEPOSIT) {
        expected_balance = initial_balance + (num_threads * amount_per_thread);
    } else {
        int max_possible = (int)((initial_balance + 1e-9) / amount_per_thread);
        int expected_successes = (num_threads < max_possible) ? num_threads : max_possible;
        expected_balance = initial_balance - (expected_successes * amount_per_thread);
    }

    printf("\n====================================================================\n");
    printf("  RACE-CONDITION STRESS TEST (UNSAFE MODE — NO MUTEXES)\n");
    printf("====================================================================\n");
    printf("Target Account     : %d (%s)\n", acc->account_id, acc->owner_name);
    printf("Operation          : %d concurrent %s(s) of $%.2f each\n",
           num_threads,
           (op_type == TX_DEPOSIT) ? "DEPOSIT" : "WITHDRAWAL",
           amount_per_thread);
    printf("Initial Balance    : $%.2f\n", initial_balance);

    for (int i = 0; i < num_threads; i++) {
        tasks[i].thread_index = i + 1;
        tasks[i].target_account = acc;
        tasks[i].type = op_type;
        tasks[i].amount = amount_per_thread;
        tasks[i].delay_us = 15000;
        tasks[i].success = 0;

        if (pthread_create(&threads[i], NULL, atm_worker_unsafe, &tasks[i]) != 0) {
            fprintf(stderr, "[Error] Failed to spawn stress thread #%d\n", i + 1);
        }
    }

    for (int i = 0; i < num_threads; i++) {
        pthread_join(threads[i], NULL);
    }

    double actual_balance = acc->balance;
    double discrepancy = actual_balance - expected_balance;
    int race_detected = (fabs(discrepancy) > 1e-6);

    printf("Expected Balance   : $%.2f\n", expected_balance);
    printf("Actual Balance     : $%.2f\n", actual_balance);
    printf("Discrepancy        : $%.2f\n", discrepancy);
    if (race_detected) {
        printf("Result             : [RACE CONDITION DETECTED — LOST UPDATES OCCURRED!]\n");
    } else {
        printf("Result             : [No discrepancy detected on this run — try more threads]\n");
    }
    printf("====================================================================\n");

    append_phase1_log((op_type == TX_DEPOSIT) ? "STRESS_DEPOSIT" : "STRESS_WITHDRAW",
                      acc->account_id,
                      num_threads,
                      initial_balance,
                      expected_balance,
                      actual_balance,
                      race_detected);
    printf("[Log] Summary appended to '%s'.\n", PHASE1_LOG_FILE);

    free(threads);
    free(tasks);
}
