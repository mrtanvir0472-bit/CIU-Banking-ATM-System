#include "bank.h"

int main(void)
{
    static Bank bank;
    int choice;

    load_bank(&bank);

    while (1) {
        printf("\n===== BANKING SYSTEM =====\n");
        printf("1. Create Account\n2. Customer Login\n3. Admin Menu\n4. Exit\n");
        choice = (int)get_number("Enter Choice: ");
        if (feof(stdin))
            return 0;

        if (choice == 1) {
            create_account(&bank);
            save_bank(&bank);
        } else if (choice == 2) {
            customer_login(&bank);
            save_bank(&bank);
        } else if (choice == 3) {
            admin_menu(&bank);
            save_bank(&bank);
        } else if (choice == 4) {
            save_bank(&bank);
            printf("Thank You!\n");
            return 0;
        } else {
            printf("Invalid Choice!\n");
        }
    }
}
