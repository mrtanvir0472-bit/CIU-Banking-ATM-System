# CIU Banking and ATM Transaction Simulation System
 
CSE 0613 111L - Structured Programming Lab, Autumn'26 (Project 7). Written in C.
 
## Files
| File | Owner | Content |
|------|-------|---------|
| bank.h | common | structures, constants, function prototypes |
| main.c | Jannatun | main menu |
| accounts.c | Jannatun (Member 1) | create account, login, PIN lock, admin menu |
| transactions.c | Munaz (Member 2) | deposit, withdraw, transfer, customer menu |
| reports.c | Tanvir (Member 3) | history, statements, daily summary, reconciliation, audit log, file save/load |
 
## Compile
    gcc main.c accounts.c transactions.c reports.c -o bank
 
## Run
    ./bank        (Windows: .\bank)
 
## Notes
- Admin PIN: 2468
- Data is saved in `bank.dat`; security events in `audit_log.txt`
 