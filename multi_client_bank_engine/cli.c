/*
 * Module: Interactive Ubuntu CLI Menu & Input Validation
 * Owner:  Muhammad Sultan (2024-CS-667)
 * Phase:  1 (50% Milestone)
 */

#include "cli.h"
#include "atm_threads.h"
#include "stress_test.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_menu(void) {
    printf("\n====================================================\n");
    printf("   MULTI-CLIENT BANK TRANSACTION ENGINE (PHASE 1)   \n");
    printf("====================================================\n");
    printf("  1. Create New Account\n");
    printf("  2. View All Accounts\n");
    printf("  3. Deposit Money (Single-Threaded)\n");
    printf("  4. Withdraw Money (Single-Threaded)\n");
    printf("  5. Simulate Concurrent ATM Sessions (Unsafe Mode)\n");
    printf("  6. Run Race-Condition Stress Test (Lost Updates)\n");
    printf("  7. Save & Exit\n");
    printf("----------------------------------------------------\n");
}

static int read_line(char *buf, size_t size) {
    if (!fgets(buf, (int)size, stdin)) {
        return 0;
    }
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }
    return 1;
}

static int read_int(const char *prompt, int min_val, int max_val, int *out_val) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!read_line(buf, sizeof(buf))) {
            return 0;
        }
        char *p = buf;
        while (isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            printf("[Invalid Input] Please enter a whole number.\n");
            continue;
        }
        errno = 0;
        char *endptr = NULL;
        long val = strtol(p, &endptr, 10);
        while (isspace((unsigned char)*endptr)) {
            endptr++;
        }
        if (errno == ERANGE || *endptr != '\0' || val < min_val || val > max_val) {
            printf("[Invalid Input] Enter an integer between %d and %d.\n", min_val, max_val);
            continue;
        }
        *out_val = (int)val;
        return 1;
    }
}

static int read_double(const char *prompt, double min_val, double max_val, double *out_val) {
    char buf[128];
    while (1) {
        printf("%s", prompt);
        if (!read_line(buf, sizeof(buf))) {
            return 0;
        }
        char *p = buf;
        while (isspace((unsigned char)*p)) {
            p++;
        }
        if (*p == '\0') {
            printf("[Invalid Input] Please enter a numeric amount.\n");
            continue;
        }
        errno = 0;
        char *endptr = NULL;
        double val = strtod(p, &endptr);
        while (isspace((unsigned char)*endptr)) {
            endptr++;
        }
        if (errno == ERANGE || *endptr != '\0' || val < min_val || val > max_val) {
            printf("[Invalid Input] Enter an amount between %.2f and %.2f.\n", min_val, max_val);
            continue;
        }
        *out_val = val;
        return 1;
    }
}

static int read_nonempty_string(const char *prompt, char *out, size_t max_len) {
    char buf[256];
    while (1) {
        printf("%s", prompt);
        if (!read_line(buf, sizeof(buf))) {
            return 0;
        }
        char *start = buf;
        while (isspace((unsigned char)*start)) {
            start++;
        }
        size_t len = strlen(start);
        while (len > 0 && isspace((unsigned char)start[len - 1])) {
            start[--len] = '\0';
        }
        if (len == 0) {
            printf("[Invalid Input] Field cannot be empty.\n");
            continue;
        }
        strncpy(out, start, max_len - 1);
        out[max_len - 1] = '\0';
        return 1;
    }
}

static void handle_create_account(BankDatabase *db) {
    int id = 0;
    char name[MAX_NAME_LEN];
    double balance = 0.0;

    if (!read_int("Enter New Account ID (1 - 999999): ", 1, 999999, &id)) return;
    if (find_account(db, id) != NULL) {
        printf("[Error] Account ID %d already exists.\n", id);
        return;
    }
    if (!read_nonempty_string("Enter Owner Name: ", name, sizeof(name))) return;
    if (!read_double("Enter Initial Balance ($ >= 0): ", 0.0, 100000000.0, &balance)) return;

    int res = create_account(db, id, name, balance);
    if (res == 0) {
        printf("[Success] Account %d (%s) created with $%.2f.\n", id, name, balance);
    } else if (res == -2) {
        printf("[Error] Maximum account limit (%d) reached.\n", MAX_ACCOUNTS);
    } else {
        printf("[Error] Could not create account.\n");
    }
}

static void handle_single_deposit(BankDatabase *db) {
    int id = 0;
    double amount = 0.0;
    if (!read_int("Enter Account ID: ", 1, 999999, &id)) return;
    if (!read_double("Enter Deposit Amount ($ > 0): ", 0.01, 100000000.0, &amount)) return;

    int res = deposit_single(db, id, amount);
    if (res == 0) {
        Account *acc = find_account(db, id);
        printf("[Success] Deposited $%.2f. New balance: $%.2f\n", amount, acc->balance);
    } else {
        printf("[Error] Account ID %d not found.\n", id);
    }
}

static void handle_single_withdraw(BankDatabase *db) {
    int id = 0;
    double amount = 0.0;
    if (!read_int("Enter Account ID: ", 1, 999999, &id)) return;
    if (!read_double("Enter Withdrawal Amount ($ > 0): ", 0.01, 100000000.0, &amount)) return;

    int res = withdraw_single(db, id, amount);
    if (res == 0) {
        Account *acc = find_account(db, id);
        printf("[Success] Withdrew $%.2f. New balance: $%.2f\n", amount, acc->balance);
    } else if (res == -3) {
        printf("[Error] Insufficient funds.\n");
    } else {
        printf("[Error] Account ID %d not found.\n", id);
    }
}

static void handle_concurrent_atm_sim(BankDatabase *db) {
    int id = 0, num_dep = 0, num_wd = 0;
    double dep_amt = 0.0, wd_amt = 0.0;

    if (!read_int("Enter Target Account ID (e.g., 101): ", 1, 999999, &id)) return;
    Account *acc = find_account(db, id);
    if (!acc) {
        printf("[Error] Account ID %d not found.\n", id);
        return;
    }

    if (!read_int("Number of concurrent Deposit ATM threads (0 - 50): ", 0, 50, &num_dep)) return;
    if (num_dep > 0) {
        if (!read_double("Deposit amount per thread ($): ", 0.01, 1000000.0, &dep_amt)) return;
    }

    if (!read_int("Number of concurrent Withdrawal ATM threads (0 - 50): ", 0, 50, &num_wd)) return;
    if (num_wd > 0) {
        if (!read_double("Withdrawal amount per thread ($): ", 0.01, 1000000.0, &wd_amt)) return;
    }

    run_concurrent_atm_simulation(acc, num_dep, dep_amt, num_wd, wd_amt);
}

static void handle_stress_test(BankDatabase *db) {
    int id = 0, op_choice = 0, num_threads = 0;
    double amount = 0.0;

    if (!read_int("Enter Target Account ID (e.g., 101): ", 1, 999999, &id)) return;
    Account *acc = find_account(db, id);
    if (!acc) {
        printf("[Error] Account ID %d not found.\n", id);
        return;
    }

    printf("Select Stress Test Operation:\n");
    printf("  1. Concurrent Withdrawals (e.g., 10 threads x $100 from $1000)\n");
    printf("  2. Concurrent Deposits    (e.g., 10 threads x $100)\n");
    if (!read_int("Choice (1 or 2): ", 1, 2, &op_choice)) return;
    if (!read_int("Number of concurrent ATM threads (2 - 100): ", 2, 100, &num_threads)) return;
    if (!read_double("Amount per thread ($): ", 0.01, 1000000.0, &amount)) return;

    TransactionType op = (op_choice == 2) ? TX_DEPOSIT : TX_WITHDRAW;
    run_race_condition_stress_test(acc, op, num_threads, amount);
}

void run_cli_loop(BankDatabase *db) {
    int choice = 0;
    while (1) {
        print_menu();
        if (!read_int("Select an option (1-7): ", 1, 7, &choice)) {
            printf("\n[Exit] Input stream closed. Saving accounts...\n");
            save_accounts(db, ACCOUNTS_FILE);
            break;
        }

        switch (choice) {
            case 1:
                handle_create_account(db);
                break;
            case 2:
                print_all_accounts(db);
                break;
            case 3:
                handle_single_deposit(db);
                break;
            case 4:
                handle_single_withdraw(db);
                break;
            case 5:
                handle_concurrent_atm_sim(db);
                break;
            case 6:
                handle_stress_test(db);
                break;
            case 7:
                if (save_accounts(db, ACCOUNTS_FILE) == 0) {
                    printf("[Saved] Accounts persisted to '%s'. Goodbye!\n", ACCOUNTS_FILE);
                }
                return;
            default:
                break;
        }
    }
}
