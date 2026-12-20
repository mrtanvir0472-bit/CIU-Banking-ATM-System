#include <stdio.h>
#include <string.h>
#include <time.h>

#define MAX_ACCOUNTS     100
#define MAX_TRANSACTIONS 5000
#define NAME_LEN         50
#define NOTE_LEN         20

#define MIN_BALANCE      500.0
#define DAILY_LIMIT      50000.0
#define MAX_AMOUNT       1000000.0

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

Account *find_account(Bank *bank, long accNo);

static int today_date(void)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    return (t->tm_year + 1900) * 10000 + (t->tm_mon + 1) * 100 + t->tm_mday;
}

static int is_valid_amount(double amount)
{
    return amount > 0 && amount <= MAX_AMOUNT;
}

void record_transaction(Bank *bank, long accNo, TxnType type, double amount,
                        long other, double balanceAfter, TxnStatus status)
{
    Transaction t;

    if (bank->txnCount >= MAX_TRANSACTIONS)
        return;

    t.id = bank->txnCount + 1;
    t.accNo = accNo;
    t.type = type;
    t.amount = amount;
    t.timestamp = time(NULL);
    t.balanceAfter = balanceAfter;
    t.status = status;

    if (type == TXN_TRANSFER_OUT || type == TXN_TRANSFER_IN)
        t.details.counterparty = other;
    else if (type == TXN_DEPOSIT)
        strcpy(t.details.note, "Cash deposit");
    else
        strcpy(t.details.note, "Cash withdrawal");

    bank->history[bank->txnCount] = t;
    bank->txnCount++;
}

static int fail(Bank *bank, Account *acc, TxnType type, double amount,
                long other, const char *message)
{
    printf("%s\n", message);
    record_transaction(bank, acc->accNo, type, amount, other,
                       acc->balance, STATUS_FAILED);
    return 0;
}

int deposit(Bank *bank, long accNo, double amount)
{
    Account *acc = find_account(bank, accNo);

    if (acc == NULL)
        return 0;
    if (!is_valid_amount(amount))
        return fail(bank, acc, TXN_DEPOSIT, amount, 0, "Invalid amount.");

    acc->balance = acc->balance + amount;
    record_transaction(bank, accNo, TXN_DEPOSIT, amount, 0,
                       acc->balance, STATUS_SUCCESS);
    printf("Deposit successful. New balance: %.2f\n", acc->balance);
    return 1;
}

int withdraw(Bank *bank, long accNo, double amount)
{
    Account *acc = find_account(bank, accNo);
    int today = today_date();

    if (acc == NULL)
        return 0;
    if (!is_valid_amount(amount))
        return fail(bank, acc, TXN_WITHDRAWAL, amount, 0, "Invalid amount.");

    if (acc->lastWithdrawDate != today) {
        acc->withdrawnToday = 0;
        acc->lastWithdrawDate = today;
    }

    if (amount > acc->balance)
        return fail(bank, acc, TXN_WITHDRAWAL, amount, 0, "Insufficient funds.");
    if (acc->balance - amount < MIN_BALANCE)
        return fail(bank, acc, TXN_WITHDRAWAL, amount, 0, "Balance cannot go below the minimum balance.");
    if (acc->withdrawnToday + amount > DAILY_LIMIT)
        return fail(bank, acc, TXN_WITHDRAWAL, amount, 0, "Daily withdrawal limit exceeded.");

    acc->balance = acc->balance - amount;
    acc->withdrawnToday = acc->withdrawnToday + amount;
    record_transaction(bank, accNo, TXN_WITHDRAWAL, amount, 0,
                       acc->balance, STATUS_SUCCESS);
    printf("Withdrawal successful. New balance: %.2f\n", acc->balance);
    return 1;
}

int transfer(Bank *bank, long fromAcc, long toAcc, double amount)
{
    Account *from = find_account(bank, fromAcc);
    Account *to = find_account(bank, toAcc);

    if (from == NULL)
        return 0;
    if (to == NULL || fromAcc == toAcc) {
        printf("Invalid destination account.\n");
        return 0;
    }
    if (!is_valid_amount(amount))
        return fail(bank, from, TXN_TRANSFER_OUT, amount, toAcc, "Invalid amount.");
    if (amount > from->balance)
        return fail(bank, from, TXN_TRANSFER_OUT, amount, toAcc, "Insufficient funds.");
    if (from->balance - amount < MIN_BALANCE)
        return fail(bank, from, TXN_TRANSFER_OUT, amount, toAcc, "Balance cannot go below the minimum balance.");

    from->balance = from->balance - amount;
    to->balance = to->balance + amount;
    record_transaction(bank, fromAcc, TXN_TRANSFER_OUT, amount, toAcc,
                       from->balance, STATUS_SUCCESS);
    record_transaction(bank, toAcc, TXN_TRANSFER_IN, amount, fromAcc,
                       to->balance, STATUS_SUCCESS);
    printf("Transfer successful. New balance: %.2f\n", from->balance);
    return 1;
}

static void clear_line(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ;
}

double get_number(const char *prompt)
{
    double x;

    printf("%s", prompt);
    while (scanf("%lf", &x) != 1) {
        if (feof(stdin))
            return 0;
        clear_line();
        printf("Invalid input. Try again: ");
    }
    clear_line();
    return x;
}

void transaction_menu(Bank *bank, long accNo)
{
    Account *acc = find_account(bank, accNo);
    int choice;

    if (acc == NULL)
        return;

    do {
        printf("\n1. Deposit\n2. Withdraw\n3. Transfer\n4. Check balance\n0. Back\n");
        choice = (int)get_number("Choice: ");

        if (choice == 1) {
            deposit(bank, accNo, get_number("Amount: "));
        } else if (choice == 2) {
            withdraw(bank, accNo, get_number("Amount: "));
        } else if (choice == 3) {
            long target = (long)get_number("Destination account: ");
            transfer(bank, accNo, target, get_number("Amount: "));
        } else if (choice == 4) {
            printf("Balance: %.2f\n", acc->balance);
        } else if (choice != 0) {
            printf("Invalid choice.\n");
        }
    } while (choice != 0);
}
