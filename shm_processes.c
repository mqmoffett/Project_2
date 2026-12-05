#define _DEFAULT_SOURCE
#include <errno.h>
#include <limits.h>
#include <semaphore.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    int BankAccount;
    sem_t mutex;
} Account;

static volatile sig_atomic_t stopping;

static void stop(int signal_number)
{
    (void)signal_number;
    stopping = 1;
}

static void dad(Account *account)
{
    int localBalance = account->BankAccount;
    if (rand() % 2) {
        printf("Dear Old Dad: Last Checking Balance = $%d\n", localBalance);
    } else if (localBalance >= 100) {
        printf("Dear old Dad: Thinks Student has enough Cash ($%d)\n", localBalance);
    } else {
        int amount = rand() % 101;
        if (amount % 2 == 0) {
            localBalance += amount;
            account->BankAccount = localBalance;
            printf("Dear old Dad: Deposits $%d / Balance = $%d\n", amount, localBalance);
        } else {
            puts("Dear old Dad: Doesn't have any money to give");
        }
    }
}

static void mom(Account *account)
{
    int localBalance = account->BankAccount;
    if (localBalance <= 100) {
        int amount = rand() % 126;
        localBalance += amount;
        account->BankAccount = localBalance;
        printf("Lovable Mom: Deposits $%d / Balance = $%d\n", amount, localBalance);
    } else {
        printf("Loveable Mom: Thinks Student has enough Cash ($%d)\n", localBalance);
    }
}

static void student(Account *account, const char *name)
{
    int localBalance = account->BankAccount;
    if (rand() % 2) {
        printf("%s: Last Checking Balance = $%d\n", name, localBalance);
        return;
    }
    int need = rand() % 51;
    printf("Poor Student needs $%d\n", need);
    if (need <= localBalance) {
        localBalance -= need;
        account->BankAccount = localBalance;
        printf("%s: Withdraws $%d / Balance = $%d\n", name, need, localBalance);
    } else {
        printf("%s: Not Enough Cash ($%d)\n", name, localBalance);
    }
}

/* Dad is 0, Mom is -1, and each student has a positive number. */
static int simulate(Account *account, int role, int students)
{
    char name[48];
    if (role > 0 && students > 1)
        snprintf(name, sizeof name, "Poor Student #%d", role);
    else
        snprintf(name, sizeof name, "%s", role < 0 ? "Loveable Mom" :
                 role == 0 ? "Dear Old Dad" : "Poor Student");

    srand((unsigned)time(NULL) ^ (unsigned)getpid());
    while (!stopping) {
        sleep(rand() % (role < 0 ? 11 : 6));
        if (stopping) break;
        printf("%s: Attempting to Check Balance\n", name);
        if (sem_wait(&account->mutex) == -1) {
            if (errno == EINTR) continue;
            perror("sem_wait");
            return 1;
        }
        if (role == 0) dad(account);
        else if (role < 0) mom(account);
        else student(account, name);
        if (sem_post(&account->mutex) == -1) {
            perror("sem_post");
            return 1;
        }
    }
    return 0;
}

static int count_arg(const char *s, int max)
{
    char *end;
    errno = 0;
    long n = strtol(s, &end, 10);
    return errno || *end || n < 1 || n > max ? 0 : (int)n;
}

int main(int argc, char **argv)
{
    int parents = 1, students = 1;
    if (argc == 3) {
        parents = count_arg(argv[1], 2);
        students = count_arg(argv[2], INT_MAX - 1);
    }
    if ((argc != 1 && argc != 3) || !parents || !students) {
        fprintf(stderr, "Usage: %s [1-or-2-parents positive-student-count]\n", argv[0]);
        return 1;
    }
    int workers = students + (parents - 1);
    pid_t *children = calloc((size_t)workers, sizeof *children);
    if (!children) { perror("calloc"); return 1; }
    int id = shmget(IPC_PRIVATE, sizeof(Account), IPC_CREAT | 0600);
    if (id == -1) { perror("shmget"); free(children); return 1; }
    Account *account = shmat(id, NULL, 0);
    /* The segment disappears after the last process detaches. */
    shmctl(id, IPC_RMID, NULL);
    if (account == (void *)-1) { perror("shmat"); free(children); return 1; }
    account->BankAccount = 0;
    if (sem_init(&account->mutex, 1, 1) == -1) {
        perror("sem_init"); shmdt(account); free(children); return 1;
    }
    struct sigaction action = {0};
    action.sa_handler = stop;
    sigemptyset(&action.sa_mask);
    sigaction(SIGTERM, &action, NULL);
    sigaction(SIGINT, &action, NULL);
    setvbuf(stdout, NULL, _IOLBF, 0);

    int started = 0, result = 0;
    while (started < workers && !stopping) {
        pid_t pid = fork();
        if (pid == -1) { perror("fork"); result = 1; break; }
        if (pid == 0) {
            int role = started == students ? -1 : started + 1;
            int status = simulate(account, role, students);
            shmdt(account);
            _exit(status);
        }
        children[started++] = pid;
    }
    if (started == workers) result = simulate(account, 0, students);
    for (int i = 0; i < started; i++) kill(children[i], SIGTERM);
    for (int i = 0; i < started; i++)
        while (waitpid(children[i], NULL, 0) == -1 && errno == EINTR) {}
    sem_destroy(&account->mutex);
    shmdt(account);
    free(children);
    return result;
}
