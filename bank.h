/* bank.h - common definitions for the Banking and ATM project
   (shared by main.c, accounts.c, transactions.c, reports.c) */
#ifndef BANK_H
#define BANK_H


#include <stdio.h>
#include <string.h>
#include <time.h>

#define MAX_ACCOUNTS     100
#define MAX_TRANSACTIONS 5000
#define NAME_LEN         50
#define NOTE_LEN         20
#define MAX_ATTEMPTS     3
#define ADMIN_PIN        2468

#define MIN_BALANCE      500.0
#define DAILY_LIMIT      50000.0
#define MAX_AMOUNT       1000000.0

#define DATA_FILE        "bank.dat"
#define AUDIT_FILE       "audit_log.txt"

typedef enum { ACC_SAVINGS, ACC_CURRENT } AccountType;
typedef enum { TXN_DEPOSIT, TXN_WITHDRAWAL, TXN_TRANSFER_OUT, TXN_TRANSFER_IN } TxnType;
typedef enum { STATUS_SUCCESS, STATUS_FAILED } TxnStatus;

typedef struct {
    long          accNo;
    char          name[NAME_LEN];
    AccountType   type;
    double        balance;
    unsigned long pinHash;
    int           failedAttempts;
    int           locked;
    double        withdrawnToday;
    int           lastWithdrawDate;
} Account;

/* Union: transfer hole counterparty account, onno hole note */
typedef union {
    long counterparty;
    char note[NOTE_LEN];
} Details;

typedef struct {
    int       id;
    long      accNo;
    TxnType   type;
    double    amount;
    time_t    timestamp;
    double    balanceAfter;
    TxnStatus status;
    Details   details;
} Transaction;

typedef struct {
    Account     accounts[MAX_ACCOUNTS];
    int         accountCount;
    Transaction history[MAX_TRANSACTIONS];
    int         txnCount;
} Bank;

/* ---------------- Function prototypes ---------------- */
/* Common helpers */
void     clear_line(void);
double   get_number(const char *prompt);
int      today_date(void);
int      is_valid_amount(double amount);
Account *find_account(Bank *bank, long accNo);

/* Member 3 */
int  save_bank(Bank *bank);
int  load_bank(Bank *bank);
void log_event(long accNo, const char *event);
void show_audit_log(void);
void mini_statement(Bank *bank, long accNo);
void statement_by_date(Bank *bank, long accNo);
void daily_summary(Bank *bank);
void reconcile(Bank *bank);

/* Member 2 */
void record_transaction(Bank *bank, long accNo, TxnType type, double amount,
                        long other, double balanceAfter, TxnStatus status);
int  deposit(Bank *bank, long accNo, double amount);
int  withdraw(Bank *bank, long accNo, double amount);
int  transfer(Bank *bank, long fromAcc, long toAcc, double amount);
void transaction_menu(Bank *bank, long accNo);

/* Member 1 */
void create_account(Bank *bank);
void customer_login(Bank *bank);
void admin_menu(Bank *bank);

#endif
