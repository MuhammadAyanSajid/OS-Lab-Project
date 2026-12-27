#include "accounts.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    int account_id;
    char owner_name[MAX_NAME_LEN];
    double balance;
} AccountRecord;

void init_database(BankDatabase *db) {
    if (!db) {
        return;
    }
    memset(db, 0, sizeof(BankDatabase));
    if (load_accounts(db, ACCOUNTS_FILE) != 0) {
        printf("[Init] '%s' not found. Seeding 3 default accounts...\n", ACCOUNTS_FILE);
        seed_default_accounts(db);
        if (save_accounts(db, ACCOUNTS_FILE) == 0) {
            printf("[Init] Default accounts saved to '%s'.\n", ACCOUNTS_FILE);
        }
    } else {
        printf("[Init] Loaded %d account(s) from '%s'.\n", db->count, ACCOUNTS_FILE);
    }
}

void destroy_database(BankDatabase *db) {
    if (!db) {
        return;
    }
    for (int i = 0; i < db->count; i++) {
        pthread_mutex_destroy(&db->accounts[i].lock);
    }
}

void seed_default_accounts(BankDatabase *db) {
    if (!db) {
        return;
    }
    db->count = 0;
    create_account(db, 101, "Ayan", 1000.00);
    create_account(db, 102, "Husnain", 1000.00);
    create_account(db, 103, "Sultan", 1000.00);
}

int load_accounts(BankDatabase *db, const char *filename) {
    if (!db || !filename) {
        return -1;
    }

    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        return -1;
    }

    int count = 0;
    if (fread(&count, sizeof(int), 1, fp) != 1 || count < 0 || count > MAX_ACCOUNTS) {
        fclose(fp);
        return -1;
    }

    db->count = 0;
    for (int i = 0; i < count; i++) {
        AccountRecord rec;
        if (fread(&rec, sizeof(AccountRecord), 1, fp) != 1) {
            fclose(fp);
            return -1;
        }
        Account *acc = &db->accounts[db->count];
        acc->account_id = rec.account_id;
        strncpy(acc->owner_name, rec.owner_name, MAX_NAME_LEN - 1);
        acc->owner_name[MAX_NAME_LEN - 1] = '\0';
        acc->balance = rec.balance;
        pthread_mutex_init(&acc->lock, NULL);
        db->count++;
    }

    fclose(fp);
    return 0;
}

int save_accounts(const BankDatabase *db, const char *filename) {
    if (!db || !filename) {
        return -1;
    }

    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        perror("[Error] Unable to open accounts file for writing");
        return -1;
    }

    if (fwrite(&db->count, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        return -1;
    }

    for (int i = 0; i < db->count; i++) {
        AccountRecord rec;
        rec.account_id = db->accounts[i].account_id;
        strncpy(rec.owner_name, db->accounts[i].owner_name, MAX_NAME_LEN - 1);
        rec.owner_name[MAX_NAME_LEN - 1] = '\0';
        rec.balance = db->accounts[i].balance;

        if (fwrite(&rec, sizeof(AccountRecord), 1, fp) != 1) {
            fclose(fp);
            return -1;
        }
    }

    fclose(fp);
    return 0;
}

Account *find_account(BankDatabase *db, int account_id) {
    if (!db) {
        return NULL;
    }
    for (int i = 0; i < db->count; i++) {
        if (db->accounts[i].account_id == account_id) {
            return &db->accounts[i];
        }
    }
    return NULL;
}

int create_account(BankDatabase *db, int account_id, const char *owner_name, double initial_balance) {
    if (!db || !owner_name || account_id <= 0 || initial_balance < 0.0) {
        return -1;
    }
    if (db->count >= MAX_ACCOUNTS) {
        return -2;
    }
    if (find_account(db, account_id) != NULL) {
        return -3;
    }

    Account *acc = &db->accounts[db->count];
    acc->account_id = account_id;
    strncpy(acc->owner_name, owner_name, MAX_NAME_LEN - 1);
    acc->owner_name[MAX_NAME_LEN - 1] = '\0';
    acc->balance = initial_balance;
    pthread_mutex_init(&acc->lock, NULL);

    db->count++;
    return 0;
}

int deposit_single(BankDatabase *db, int account_id, double amount, int safe_mode) {
    if (amount <= 0.0) {
        return -1;
    }
    Account *acc = find_account(db, account_id);
    if (!acc) {
        return -2;
    }
    if (safe_mode) {
        pthread_mutex_lock(&acc->lock);
    }
    acc->balance += amount;
    if (safe_mode) {
        pthread_mutex_unlock(&acc->lock);
    }
    return 0;
}

int withdraw_single(BankDatabase *db, int account_id, double amount, int safe_mode) {
    if (amount <= 0.0) {
        return -1;
    }
    Account *acc = find_account(db, account_id);
    if (!acc) {
        return -2;
    }
    int status = 0;
    if (safe_mode) {
        pthread_mutex_lock(&acc->lock);
    }
    if (acc->balance < amount) {
        status = -3;
    } else {
        acc->balance -= amount;
    }
    if (safe_mode) {
        pthread_mutex_unlock(&acc->lock);
    }
    return status;
}

void print_all_accounts(const BankDatabase *db) {
    if (!db || db->count == 0) {
        printf("\nNo accounts found in the bank database.\n");
        return;
    }

    printf("\n+------------+----------------------------------+----------------+\n");
    printf("| Account ID | Owner Name                       | Balance ($)    |\n");
    printf("+------------+----------------------------------+----------------+\n");
    for (int i = 0; i < db->count; i++) {
        printf("| %-10d | %-32s | %14.2f |\n",
               db->accounts[i].account_id,
               db->accounts[i].owner_name,
               db->accounts[i].balance);
    }
    printf("+------------+----------------------------------+----------------+\n");
}
