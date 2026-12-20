#include "bank.h"

static unsigned long hash_pin(const char pin[])
{
    unsigned long h = 5381;
    int i;

    for (i = 0; pin[i]; i++)
        h = h * 33 + pin[i];
    return h;
}

Account *find_account(Bank *bank, long accNo)
{
    int i;

    for (i = 0; i < bank->accountCount; i++) {
        if (bank->accounts[i].accNo == accNo)
            return &bank->accounts[i];
    }
    return NULL;
}

void create_account(Bank *bank)
{
    Account a = {0};
    char pin[10];
    int type;
    double amount;
    long accNo;

    if (bank->accountCount >= MAX_ACCOUNTS) {
        printf("Account limit reached!\n");
        return;
    }

    accNo = (long)get_number("\nEnter Account Number: ");
    if (accNo <= 0 || find_account(bank, accNo) != NULL) {
        printf("Invalid or already exists!\n");
        return;
    }

    printf("Enter Name (one word): ");
    scanf("%49s", a.name);
    clear_line();

    type = (int)get_number("Type (1 = Savings, 2 = Current): ");
    if (type != 1 && type != 2) {
        printf("Invalid type!\n");
        return;
    }
    a.type = (type == 1) ? ACC_SAVINGS : ACC_CURRENT;

    amount = get_number("Initial Deposit: ");
    if (!is_valid_amount(amount)) {
        printf("Invalid deposit!\n");
        return;
    }

    printf("Create 4-digit PIN: ");
    scanf("%9s", pin);
    clear_line();
    if (strlen(pin) != 4 || strspn(pin, "0123456789") != 4) {
        printf("PIN must be exactly 4 digits!\n");
        return;
    }

    a.accNo = accNo;
    a.pinHash = hash_pin(pin);
    bank->accounts[bank->accountCount] = a;
    bank->accountCount++;

    deposit(bank, accNo, amount);
    log_event(accNo, "Account created");
    printf("\nAccount Created Successfully!\n");
}

void customer_login(Bank *bank)
{
    char pin[10];
    Account *acc;
    int choice = -1;

    acc = find_account(bank, (long)get_number("\nEnter Account Number: "));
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

    if (hash_pin(pin) != acc->pinHash) {
        acc->failedAttempts++;
        if (acc->failedAttempts >= MAX_ATTEMPTS) {
            acc->locked = 1;
            printf("Wrong PIN! Account Locked!\n");
            log_event(acc->accNo, "Account locked after 3 wrong PINs");
        } else {
            printf("Wrong PIN! Attempts remaining: %d\n",
                   MAX_ATTEMPTS - acc->failedAttempts);
        }
        return;
    }

    acc->failedAttempts = 0;
    printf("\nLogin Successful! Welcome, %s\n", acc->name);
    log_event(acc->accNo, "Login successful");

    while (choice != 0) {
        printf("\n1. Transactions\n2. Mini statement\n3. Statement by date\n0. Logout\n");
        choice = (int)get_number("Choice: ");

        if (choice == 1)
            transaction_menu(bank, acc->accNo);
        else if (choice == 2)
            mini_statement(bank, acc->accNo);
        else if (choice == 3)
            statement_by_date(bank, acc->accNo);
        else if (choice != 0)
            printf("Invalid choice.\n");
    }
}

void admin_menu(Bank *bank)
{
    Account *acc;
    int choice = -1;

    if ((int)get_number("\nEnter Admin PIN: ") != ADMIN_PIN) {
        printf("Invalid Admin PIN!\n");
        return;
    }

    while (choice != 0) {
        printf("\n1. Unlock account\n2. Reconciliation check\n3. Daily summary\n4. Audit log\n0. Back\n");
        choice = (int)get_number("Choice: ");

        if (choice == 1) {
            acc = find_account(bank, (long)get_number("Enter Account Number: "));
            if (acc == NULL) {
                printf("Account not found!\n");
            } else {
                acc->locked = 0;
                acc->failedAttempts = 0;
                printf("Account Unlocked!\n");
                log_event(acc->accNo, "Account unlocked by admin");
            }
        } else if (choice == 2) {
            reconcile(bank);
        } else if (choice == 3) {
            daily_summary(bank);
        } else if (choice == 4) {
            show_audit_log();
        } else if (choice != 0) {
            printf("Invalid choice.\n");
        }
    }
}
