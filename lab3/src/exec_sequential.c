#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

int main() {
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork failed");
        return 1;
    }

    if (pid == 0) {
        // Запускаем sequential_min_max с аргументами: seed = 10, arraysize = 100
        char *args[] = {"./sequential_min_max", "10", "100", NULL};
        
        execvp(args[0], args);
        
        // Если execvp вернулся, значит произошла ошибка
        perror("execvp failed");
        exit(1);
    } else {
        int status;
        waitpid(pid, &status, 0);
        printf("Child process finished with exit code %d\n", WEXITSTATUS(status));
    }

    return 0;
}
