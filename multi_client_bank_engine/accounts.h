/*
 * Module: Account Data Structures & File Persistence
 * Owner:  Muhammad Ayan Sajid (2024-CS-661)
 * Phase:  1 (50% Milestone)
 */

#ifndef ACCOUNTS_H
#define ACCOUNTS_H

#include <pthread.h>
#include <stddef.h>

#define MAX_ACCOUNTS 100
#define MAX_NAME_LEN 64
#define ACCOUNTS_FILE "accounts.dat"

typedef struct {
    int account_id;
    char owner_name[MAX_NAME_LEN];
    double balance;
    pthread_mutex_t lock; // TODO (Phase 2): Use per-account mutex for Safe Mode synchronization
} Account;

typedef struct {
    Account accounts[MAX_ACCOUNTS];
    int count;
} BankDatabase;

void init_database(BankDatabase *db);
void destroy_database(BankDatabase *db);
int load_accounts(BankDatabase *db, const char *filename);
int save_accounts(const BankDatabase *db, const char *filename);
void seed_default_accounts(BankDatabase *db);

Account *find_account(BankDatabase *db, int account_id);
int create_account(BankDatabase *db, int account_id, const char *owner_name, double initial_balance);
int deposit_single(BankDatabase *db, int account_id, double amount);
int withdraw_single(BankDatabase *db, int account_id, double amount);
void print_all_accounts(const BankDatabase *db);

#endif /* ACCOUNTS_H */
