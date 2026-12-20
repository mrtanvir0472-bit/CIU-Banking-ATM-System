/* reports.c
   Member 3 (Tanvir): file handling, audit log, statements, daily summary, reconciliation */

#include "bank.h"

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
