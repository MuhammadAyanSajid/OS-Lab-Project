#ifndef AUDIT_IPC_H
#define AUDIT_IPC_H

#include "accounts.h"
#include <pthread.h>
#include <semaphore.h>

#define MAX_AUDIT_ENTRIES 1024
#define EOD_REPORT_FILE "eod_audit_report.txt"
#define STRESS_LOG_FILE "transaction_log.txt"

typedef struct {
    char timestamp[32];
    char operation[24];
    int from_account_id;
    int to_account_id;
    double amount;
    int safe_mode;
    int success;
    char details[96];
} AuditEntry;

typedef struct {
    AuditEntry entries[MAX_AUDIT_ENTRIES];
    int count;
    pthread_mutex_t buffer_lock;
    sem_t buffer_slots_sem;
} AuditLogManager;

void init_audit_manager(AuditLogManager *mgr);
void destroy_audit_manager(AuditLogManager *mgr);

void record_audit_event(AuditLogManager *mgr,
                        const char *operation,
                        int from_id,
                        int to_id,
                        double amount,
                        int safe_mode,
                        int success,
                        const char *details);

int generate_eod_audit_report(const BankDatabase *db,
                              AuditLogManager *mgr,
                              const char *report_filename);

#endif /* AUDIT_IPC_H */
