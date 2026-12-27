#define _POSIX_C_SOURCE 200809L

#include "audit_ipc.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    int entry_count;
    int account_count;
} PipeAuditHeader;

typedef struct {
    int account_id;
    char owner_name[MAX_NAME_LEN];
    double balance;
} PipeAccountSnapshot;

static int write_all(int fd, const void *buf, size_t len) {
    const char *ptr = (const char *)buf;
    size_t total = 0;
    while (total < len) {
        ssize_t n = write(fd, ptr + total, len - total);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        total += (size_t)n;
    }
    return 0;
}

static int read_all(int fd, void *buf, size_t len) {
    char *ptr = (char *)buf;
    size_t total = 0;
    while (total < len) {
        ssize_t n = read(fd, ptr + total, len - total);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        total += (size_t)n;
    }
    return 0;
}

void init_audit_manager(AuditLogManager *mgr) {
    if (!mgr) {
        return;
    }
    memset(mgr, 0, sizeof(AuditLogManager));
    pthread_mutex_init(&mgr->buffer_lock, NULL);
    sem_init(&mgr->buffer_slots_sem, 0, MAX_AUDIT_ENTRIES);
}

void destroy_audit_manager(AuditLogManager *mgr) {
    if (!mgr) {
        return;
    }
    pthread_mutex_destroy(&mgr->buffer_lock);
    sem_destroy(&mgr->buffer_slots_sem);
}

void record_audit_event(AuditLogManager *mgr,
                        const char *operation,
                        int from_id,
                        int to_id,
                        double amount,
                        int safe_mode,
                        int success,
                        const char *details) {
    if (!mgr || !operation) {
        return;
    }

    if (sem_trywait(&mgr->buffer_slots_sem) != 0) {
        return;
    }

    pthread_mutex_lock(&mgr->buffer_lock);
    if (mgr->count < MAX_AUDIT_ENTRIES) {
        AuditEntry *e = &mgr->entries[mgr->count];
        time_t now = time(NULL);
        struct tm *tm_info = localtime(&now);
        if (tm_info) {
            strftime(e->timestamp, sizeof(e->timestamp), "%Y-%m-%d %H:%M:%S", tm_info);
        } else {
            snprintf(e->timestamp, sizeof(e->timestamp), "UNKNOWN_TIME");
        }

        snprintf(e->operation, sizeof(e->operation), "%s", operation);
        e->from_account_id = from_id;
        e->to_account_id = to_id;
        e->amount = amount;
        e->safe_mode = safe_mode;
        e->success = success;
        snprintf(e->details, sizeof(e->details), "%s", details ? details : "");
        mgr->count++;
    }
    pthread_mutex_unlock(&mgr->buffer_lock);
}

int generate_eod_audit_report(const BankDatabase *db,
                              AuditLogManager *mgr,
                              const char *report_filename) {
    if (!db || !mgr || !report_filename) {
        return -1;
    }

    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("[IPC Error] pipe() failed");
        return -1;
    }

    pthread_mutex_lock(&mgr->buffer_lock);
    int entry_count = mgr->count;
    AuditEntry *entries_copy = NULL;
    if (entry_count > 0) {
        entries_copy = calloc((size_t)entry_count, sizeof(AuditEntry));
        if (!entries_copy) {
            pthread_mutex_unlock(&mgr->buffer_lock);
            close(pipefd[0]);
            close(pipefd[1]);
            return -1;
        }
        memcpy(entries_copy, mgr->entries, (size_t)entry_count * sizeof(AuditEntry));
    }
    pthread_mutex_unlock(&mgr->buffer_lock);

    printf("\n[IPC] Creating child process via fork() + pipe() for End-of-Day audit...\n");
    fflush(stdout);

    pid_t pid = fork();
    if (pid < 0) {
        perror("[IPC Error] fork() failed");
        free(entries_copy);
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }

    if (pid == 0) {
        free(entries_copy);
        close(pipefd[1]);

        PipeAuditHeader hdr;
        if (read_all(pipefd[0], &hdr, sizeof(PipeAuditHeader)) != 0) {
            close(pipefd[0]);
            _exit(1);
        }

        AuditEntry *rx_entries = NULL;
        if (hdr.entry_count > 0) {
            rx_entries = calloc((size_t)hdr.entry_count, sizeof(AuditEntry));
            if (!rx_entries ||
                read_all(pipefd[0], rx_entries, (size_t)hdr.entry_count * sizeof(AuditEntry)) != 0) {
                free(rx_entries);
                close(pipefd[0]);
                _exit(1);
            }
        }

        PipeAccountSnapshot *rx_accounts = NULL;
        if (hdr.account_count > 0) {
            rx_accounts = calloc((size_t)hdr.account_count, sizeof(PipeAccountSnapshot));
            if (!rx_accounts ||
                read_all(pipefd[0], rx_accounts, (size_t)hdr.account_count * sizeof(PipeAccountSnapshot)) != 0) {
                free(rx_entries);
                free(rx_accounts);
                close(pipefd[0]);
                _exit(1);
            }
        }

        close(pipefd[0]);

        FILE *out = fopen(report_filename, "w");
        if (!out) {
            free(rx_entries);
            free(rx_accounts);
            _exit(2);
        }

        time_t now = time(NULL);
        struct tm *tm_info = localtime(&now);
        char now_str[32] = "UNKNOWN_TIME";
        if (tm_info) {
            strftime(now_str, sizeof(now_str), "%Y-%m-%d %H:%M:%S", tm_info);
        }

        fprintf(out, "========================================================================\n");
        fprintf(out, "      MULTI-CLIENT BANK TRANSACTION ENGINE — END-OF-DAY AUDIT REPORT\n");
        fprintf(out, "========================================================================\n");
        fprintf(out, "Generated At   : %s\n", now_str);
        fprintf(out, "Audit Process  : Child PID=%d (Parent PID=%d) via POSIX pipe()\n",
                (int)getpid(), (int)getppid());
        fprintf(out, "Records Passed : %d transaction(s), %d account(s)\n\n",
                hdr.entry_count, hdr.account_count);

        double total_deposits = 0.0;
        double total_withdrawals = 0.0;
        double total_transfers = 0.0;
        int ok_count = 0, fail_count = 0;

        fprintf(out, "--- SESSION TRANSACTIONS ---\n");
        if (hdr.entry_count == 0) {
            fprintf(out, "  (No transactions recorded in this session yet.)\n");
        } else {
            for (int i = 0; i < hdr.entry_count; i++) {
                AuditEntry *e = &rx_entries[i];
                if (e->success) {
                    ok_count++;
                    if (strcmp(e->operation, "DEPOSIT") == 0) {
                        total_deposits += e->amount;
                    } else if (strcmp(e->operation, "WITHDRAW") == 0) {
                        total_withdrawals += e->amount;
                    } else if (strcmp(e->operation, "TRANSFER") == 0) {
                        total_transfers += e->amount;
                    }
                } else {
                    fail_count++;
                }

                fprintf(out, "  #%03d [%s] %-10s | Mode=%-6s | Acc=%d->%d | $%9.2f | %-4s | %s\n",
                        i + 1,
                        e->timestamp,
                        e->operation,
                        e->safe_mode ? "SAFE" : "UNSAFE",
                        e->from_account_id,
                        e->to_account_id,
                        e->amount,
                        e->success ? "OK" : "FAIL",
                        e->details);
            }
        }

        double total_liquidity = 0.0;
        fprintf(out, "\n--- ACCOUNT BALANCES SNAPSHOT ---\n");
        for (int i = 0; i < hdr.account_count; i++) {
            total_liquidity += rx_accounts[i].balance;
            fprintf(out, "  Acc %-6d | %-28s | $%12.2f\n",
                    rx_accounts[i].account_id,
                    rx_accounts[i].owner_name,
                    rx_accounts[i].balance);
        }

        fprintf(out, "\n--- FINANCIAL & AUDIT SUMMARY ---\n");
        fprintf(out, "  Successful Operations : %d\n", ok_count);
        fprintf(out, "  Failed Operations     : %d\n", fail_count);
        fprintf(out, "  Total Deposited       : $%.2f\n", total_deposits);
        fprintf(out, "  Total Withdrawn       : $%.2f\n", total_withdrawals);
        fprintf(out, "  Total Transferred     : $%.2f\n", total_transfers);
        fprintf(out, "  Total Bank Liquidity  : $%.2f\n", total_liquidity);
        fprintf(out, "========================================================================\n");

        fclose(out);
        free(rx_entries);
        free(rx_accounts);
        _exit(0);
    }

    close(pipefd[0]);

    PipeAuditHeader hdr;
    hdr.entry_count = entry_count;
    hdr.account_count = db->count;

    int write_err = 0;
    if (write_all(pipefd[1], &hdr, sizeof(PipeAuditHeader)) != 0) {
        write_err = 1;
    }
    if (!write_err && entry_count > 0) {
        if (write_all(pipefd[1], entries_copy, (size_t)entry_count * sizeof(AuditEntry)) != 0) {
            write_err = 1;
        }
    }
    if (!write_err && db->count > 0) {
        PipeAccountSnapshot *snaps = calloc((size_t)db->count, sizeof(PipeAccountSnapshot));
        if (!snaps) {
            write_err = 1;
        } else {
            for (int i = 0; i < db->count; i++) {
                snaps[i].account_id = db->accounts[i].account_id;
                snprintf(snaps[i].owner_name, sizeof(snaps[i].owner_name), "%s", db->accounts[i].owner_name);
                snaps[i].balance = db->accounts[i].balance;
            }
            if (write_all(pipefd[1], snaps, (size_t)db->count * sizeof(PipeAccountSnapshot)) != 0) {
                write_err = 1;
            }
            free(snaps);
        }
    }

    close(pipefd[1]);
    free(entries_copy);

    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        perror("[IPC Error] waitpid() failed");
        return -1;
    }

    if (write_err || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "[IPC Error] Child audit process failed.\n");
        return -1;
    }

    printf("[IPC] Parent PID=%d reaped Child PID=%d cleanly. Displaying '%s':\n\n",
           (int)getpid(), (int)pid, report_filename);

    FILE *rfp = fopen(report_filename, "r");
    if (rfp) {
        char line[256];
        while (fgets(line, sizeof(line), rfp) != NULL) {
            fputs(line, stdout);
        }
        fclose(rfp);
    }

    return 0;
}
