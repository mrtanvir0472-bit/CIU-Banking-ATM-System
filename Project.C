/* ==========================================================
   CSE 0613 111L - Project 7: Banking and ATM Transaction System
   Member 1 (Jannatun): account creation, login, PIN lock, admin unlock
   Member 2 (Munaz)   : deposit, withdraw, transfer, validation
   Member 3 (Tanvir)  : history, reports, reconciliation,
                        audit log, file handling
   ========================================================== */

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
double   get_number(const char *prompt);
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

/* ==========================================================
   COMMON HELPERS
   ========================================================== */

static void clear_line(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ;
}

/* Safe number input: letter dile abar chaibe */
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

/* Account khuje ber kore. Paile pointer, na paile NULL */
Account *find_account(Bank *bank, long accNo)
{
    int i;

    for (i = 0; i < bank->accountCount; i++) {
        if (bank->accounts[i].accNo == accNo)
            return &bank->accounts[i];
    }
    return NULL;
}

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

/* PIN hash (djb2) */
static unsigned long hash_pin(const char pin[])
{
    unsigned long hash = 5381;
    int i;

    for (i = 0; pin[i] != '\0'; i++)
        hash = hash * 33 + (unsigned char)pin[i];
    return hash;
}

/* PIN thik 4 digit ki na check kore */
static int is_valid_pin(const char pin[])
{
    int i;

    if (strlen(pin) != 4)
        return 0;
    for (i = 0; i < 4; i++) {
        if (pin[i] < '0' || pin[i] > '9')
            return 0;
    }
    return 1;
}

/* ==========================================================
   MEMBER 3: FILE HANDLING + SECURITY (AUDIT) LOG
   ========================================================== */

int save_bank(Bank *bank)
{
    FILE *fp = fopen(DATA_FILE, "wb");

    if (fp == NULL) {
        printf("Error: could not save data!\n");
        return 0;
    }
    fwrite(bank, sizeof(Bank), 1, fp);
    fclose(fp);
    return 1;
}

int load_bank(Bank *bank)
{
    FILE *fp = fopen(DATA_FILE, "rb");

    bank->accountCount = 0;
    bank->txnCount = 0;
    if (fp == NULL)
        return 0;                      /* first run, file nai */

    if (fread(bank, sizeof(Bank), 1, fp) != 1 ||
        bank->accountCount < 0 || bank->accountCount > MAX_ACCOUNTS ||
        bank->txnCount < 0 || bank->txnCount > MAX_TRANSACTIONS) {
        bank->accountCount = 0;        /* file kharap hole reset */
        bank->txnCount = 0;
        fclose(fp);
        return 0;
    }
    fclose(fp);
    return 1;
}

/* Wrong PIN, lock, unlock, mismatch etc. file e likhe rakhe */
void log_event(long accNo, const char *event)
{
    FILE *fp = fopen(AUDIT_FILE, "a");
    time_t now = time(NULL);
    char timeStr[30];

    if (fp == NULL)
        return;
    strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", localtime(&now));
    fprintf(fp, "[%s] Account %ld: %s\n", timeStr, accNo, event);
    fclose(fp);
}

void show_audit_log(void)
{
    FILE *fp = fopen(AUDIT_FILE, "r");
    char line[200];

    if (fp == NULL) {
        printf("No audit log found.\n");
        return;
    }
    printf("\n===== SECURITY AUDIT LOG =====\n");
    while (fgets(line, sizeof(line), fp) != NULL)
        printf("%s", line);
    fclose(fp);
}

/* ==========================================================
   MEMBER 2: TRANSACTIONS
   ========================================================== */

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

void transaction_menu(Bank *bank, long accNo)
{
    Account *acc = find_account(bank, accNo);
    int choice;

    if (acc == NULL)
        return;

    do {
        printf("\n===== CUSTOMER MENU =====\n");
        printf("1. Deposit\n2. Withdraw\n3. Transfer\n4. Check balance\n");
        printf("5. Mini statement\n6. Statement by date\n0. Logout\n");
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
        } else if (choice == 5) {
            mini_statement(bank, accNo);
        } else if (choice == 6) {
            statement_by_date(bank, accNo);
        } else if (choice != 0) {
            printf("Invalid choice.\n");
        }

        if (choice >= 1 && choice <= 3)
            save_bank(bank);           /* Member 3: proti transaction er pore save */
    } while (choice != 0);
}

/* ==========================================================
   MEMBER 3: STATEMENTS AND REPORTS
   ========================================================== */

static const char *type_name(TxnType type)
{
    switch (type) {
        case TXN_DEPOSIT:      return "Deposit";
        case TXN_WITHDRAWAL:   return "Withdrawal";
        case TXN_TRANSFER_OUT: return "Transfer Out";
        case TXN_TRANSFER_IN:  return "Transfer In";
    }
    return "Unknown";
}

static void print_header(void)
{
    printf("\n%-4s %-16s %-13s %10s %-16s %11s %s\n",
           "ID", "Date/Time", "Type", "Amount", "Details", "Balance", "Status");
    printf("--------------------------------------------------------------------------------\n");
}

static void print_transaction(const Transaction *t)
{
    char timeStr[30];
    char detail[30];

    strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M", localtime(&t->timestamp));

    if (t->type == TXN_TRANSFER_OUT || t->type == TXN_TRANSFER_IN)
        sprintf(detail, "Acc %ld", t->details.counterparty);
    else
        strcpy(detail, t->details.note);

    printf("%-4d %-16s %-13s %10.2f %-16s %11.2f %s\n",
           t->id, timeStr, type_name(t->type), t->amount, detail,
           t->balanceAfter, t->status == STATUS_SUCCESS ? "OK" : "FAILED");
}

/* Last 5 transaction, notun age */
void mini_statement(Bank *bank, long accNo)
{
    int shown = 0;
    int i;

    printf("\n===== MINI STATEMENT (Account %ld) =====", accNo);
    print_header();

    for (i = bank->txnCount - 1; i >= 0 && shown < 5; i--) {
        if (bank->history[i].accNo == accNo) {
            print_transaction(&bank->history[i]);
            shown++;
        }
    }
    if (shown == 0)
        printf("No transactions found.\n");
}

/* Date ke YYYYMMDD number e convert kore (compare korar jonno) */
static int date_to_int(time_t t)
{
    struct tm *tm_ptr = localtime(&t);
    return (tm_ptr->tm_year + 1900) * 10000 + (tm_ptr->tm_mon + 1) * 100 + tm_ptr->tm_mday;
}

/* Date range onujayi full statement */
void statement_by_date(Bank *bank, long accNo)
{
    int from = (int)get_number("\nFrom date (YYYYMMDD, e.g. 20261201): ");
    int to = (int)get_number("To date   (YYYYMMDD, e.g. 20261231): ");
    int found = 0;
    int i;

    if (from > to) {
        printf("Invalid range! 'From' date must not be after 'To' date.\n");
        return;
    }

    printf("\n===== STATEMENT (Account %ld) =====", accNo);
    print_header();

    for (i = 0; i < bank->txnCount; i++) {
        int d = date_to_int(bank->history[i].timestamp);
        if (bank->history[i].accNo == accNo && d >= from && d <= to) {
            print_transaction(&bank->history[i]);
            found++;
        }
    }
    if (found == 0)
        printf("No transactions in this date range.\n");
}

/* Ajker sob account er summary */
void daily_summary(Bank *bank)
{
    int today = date_to_int(time(NULL));
    int depCount = 0, wdCount = 0, trCount = 0, failCount = 0;
    double depTotal = 0, wdTotal = 0, trTotal = 0;
    int i;

    for (i = 0; i < bank->txnCount; i++) {
        Transaction *t = &bank->history[i];

        if (date_to_int(t->timestamp) != today)
            continue;

        if (t->status == STATUS_FAILED) {
            failCount++;
        } else if (t->type == TXN_DEPOSIT) {
            depCount++;
            depTotal += t->amount;
        } else if (t->type == TXN_WITHDRAWAL) {
            wdCount++;
            wdTotal += t->amount;
        } else if (t->type == TXN_TRANSFER_OUT) {
            trCount++;
            trTotal += t->amount;
        }
    }

    printf("\n===== DAILY SUMMARY (%d) =====\n", today);
    printf("Deposits    : %d  (Total %.2f)\n", depCount, depTotal);
    printf("Withdrawals : %d  (Total %.2f)\n", wdCount, wdTotal);
    printf("Transfers   : %d  (Total %.2f)\n", trCount, trTotal);
    printf("Failed      : %d\n", failCount);
}

/* History theke balance abar hisab kore stored balance er sathe milay */
void reconcile(Bank *bank)
{
    int mismatch = 0;
    int i, j;

    printf("\n===== RECONCILIATION REPORT =====\n");

    for (i = 0; i < bank->accountCount; i++) {
        Account *acc = &bank->accounts[i];
        double calc = 0;
        double diff;

        for (j = 0; j < bank->txnCount; j++) {
            Transaction *t = &bank->history[j];

            if (t->accNo != acc->accNo || t->status != STATUS_SUCCESS)
                continue;

            if (t->type == TXN_DEPOSIT || t->type == TXN_TRANSFER_IN)
                calc += t->amount;
            else
                calc -= t->amount;
        }

        diff = calc - acc->balance;
        if (diff < -0.01 || diff > 0.01) {
            printf("MISMATCH! Account %ld: stored = %.2f, calculated = %.2f\n",
                   acc->accNo, acc->balance, calc);
            log_event(acc->accNo, "Reconciliation mismatch detected");
            mismatch++;
        } else {
            printf("OK        Account %ld: balance = %.2f\n", acc->accNo, acc->balance);
        }
    }

    if (mismatch == 0)
        printf("\nAll accounts matched.\n");
    else
        printf("\n%d account(s) have mismatch!\n", mismatch);
}

/* ==========================================================
   MEMBER 1: ACCOUNTS, LOGIN, ADMIN
   ========================================================== */

void create_account(Bank *bank)
{
    Account acc;
    char pin[10] = "";
    int type;

    if (bank->accountCount >= MAX_ACCOUNTS) {
        printf("Account limit reached!\n");
        return;
    }

    acc.accNo = (long)get_number("\nEnter Account Number: ");
    if (acc.accNo <= 0) {
        printf("Account number must be positive!\n");
        return;
    }
    if (find_account(bank, acc.accNo) != NULL) {
        printf("Account already exists!\n");
        return;
    }

    printf("Enter Customer Name (one word): ");
    scanf("%49s", acc.name);
    clear_line();

    type = (int)get_number("Account Type (1 = Savings, 2 = Current): ");
    if (type == 1) {
        acc.type = ACC_SAVINGS;
    } else if (type == 2) {
        acc.type = ACC_CURRENT;
    } else {
        printf("Invalid account type!\n");
        return;
    }

    acc.balance = get_number("Initial Deposit: ");
    if (!is_valid_amount(acc.balance) || acc.balance < MIN_BALANCE) {
        printf("Invalid deposit! Minimum initial deposit is %.2f\n", MIN_BALANCE);
        return;
    }

    printf("Create 4-digit PIN: ");
    scanf("%9s", pin);
    clear_line();
    if (!is_valid_pin(pin)) {
        printf("PIN must be exactly 4 digits (numbers only)!\n");
        return;
    }

    acc.pinHash = hash_pin(pin);
    acc.failedAttempts = 0;
    acc.locked = 0;
    acc.withdrawnToday = 0;
    acc.lastWithdrawDate = 0;

    bank->accounts[bank->accountCount] = acc;
    bank->accountCount++;

    /* Initial deposit history te rakha (reconciliation er jonno dorkar) */
    record_transaction(bank, acc.accNo, TXN_DEPOSIT, acc.balance, 0,
                       acc.balance, STATUS_SUCCESS);
    log_event(acc.accNo, "Account created");
    save_bank(bank);

    printf("\nAccount Created Successfully!\n");
    printf("Account Number: %ld\n", acc.accNo);
}

void customer_login(Bank *bank)
{
    char pin[10] = "";
    long accNo = (long)get_number("\nEnter Account Number: ");
    Account *acc = find_account(bank, accNo);

    if (acc == NULL) {
        printf("Account not found!\n");
        return;
    }
    if (acc->locked) {
        printf("Account is locked! Contact admin.\n");
        return;
    }

    printf("Enter PIN: ");
    scanf("%9s", pin);
    clear_line();

    if (hash_pin(pin) == acc->pinHash) {
        acc->failedAttempts = 0;
        save_bank(bank);
        log_event(accNo, "Login successful");
        printf("\nLogin Successful!\n");
        printf("Welcome, %s\n", acc->name);
        transaction_menu(bank, accNo);
    } else {
        acc->failedAttempts++;
        printf("Wrong PIN!\n");
        log_event(accNo, "Wrong PIN entered");

        if (acc->failedAttempts >= MAX_ATTEMPTS) {
            acc->locked = 1;
            printf("Account Locked!\n");
            log_event(accNo, "Account locked after 3 wrong PINs");
        } else {
            printf("Attempts remaining: %d\n", MAX_ATTEMPTS - acc->failedAttempts);
        }
        save_bank(bank);
    }
}

static void unlock_account(Bank *bank)
{
    long accNo = (long)get_number("Enter Account Number: ");
    Account *acc = find_account(bank, accNo);

    if (acc == NULL) {
        printf("Account not found!\n");
        return;
    }

    acc->locked = 0;
    acc->failedAttempts = 0;
    save_bank(bank);
    log_event(accNo, "Account unlocked by admin");
    printf("Account Unlocked!\n");
}

/* Admin menu: unlock (Member 1) + reports (Member 3) */
void admin_menu(Bank *bank)
{
    int choice;

    if ((int)get_number("\nEnter Admin PIN: ") != ADMIN_PIN) {
        printf("Invalid Admin PIN!\n");
        log_event(0, "Invalid admin PIN attempt");
        return;
    }

    do {
        printf("\n===== ADMIN MENU =====\n");
        printf("1. Unlock account\n2. Daily summary\n3. Reconciliation check\n");
        printf("4. Security audit log\n5. [DEMO] Alter a balance (to test reconciliation)\n0. Back\n");
        choice = (int)get_number("Choice: ");

        if (choice == 1) {
            unlock_account(bank);
        } else if (choice == 2) {
            daily_summary(bank);
        } else if (choice == 3) {
            reconcile(bank);
        } else if (choice == 4) {
            show_audit_log();
        } else if (choice == 5) {
            long accNo = (long)get_number("Account Number: ");
            Account *acc = find_account(bank, accNo);
            if (acc == NULL) {
                printf("Account not found!\n");
            } else {
                acc->balance = get_number("New (wrong) balance: ");
                save_bank(bank);
                log_event(accNo, "Balance altered manually (demo)");
                printf("Balance changed. Now run Reconciliation check.\n");
            }
        } else if (choice != 0) {
            printf("Invalid choice.\n");
        }
    } while (choice != 0);
}

/* ==========================================================
   MAIN
   ========================================================== */

static Bank bank;   /* static: Bank onek boro, stack e rakha jabe na */

int main(void)
{
    int choice;

    load_bank(&bank);

    do {
        printf("\n===== BANKING SYSTEM =====\n");
        printf("1. Create Account\n");
        printf("2. Customer Login\n");
        printf("3. Admin Menu\n");
        printf("4. Exit\n");

        choice = (int)get_number("Enter Choice: ");

        switch (choice) {
            case 1: create_account(&bank); break;
            case 2: customer_login(&bank); break;
            case 3: admin_menu(&bank);     break;
            case 4:
                save_bank(&bank);
                printf("Thank You!\n");
                break;
            default:
                if (feof(stdin))
                    choice = 4;
                else
                    printf("Invalid Choice!\n");
        }
    } while (choice != 4);

    return 0;
}