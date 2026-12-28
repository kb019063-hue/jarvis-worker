// Linux/POSIX peak RSS helper for 652-measure-font-cost.py.
// Fork AFTER exec of this tiny helper: the Python PNG reader's resident pages
// must not become an inherited ru_maxrss floor for the measured engine.
#define _DEFAULT_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    struct timespec start, end;
    if (clock_gettime(CLOCK_MONOTONIC, &start)) return 2;
    pid_t child = fork();
    if (child < 0) { perror("fork"); return 2; }
    if (!child) {
        execv(argv[2], argv + 2);
        perror("execv");
        _exit(127);
    }
    struct rusage usage;
    int status;
    pid_t result;
    do { result = wait4(child, &status, 0, &usage); } while (result < 0 && errno == EINTR);
    if (result < 0) { perror("wait4"); return 2; }
    if (clock_gettime(CLOCK_MONOTONIC, &end)) return 2;
    double milliseconds = 1000.0 * (end.tv_sec - start.tv_sec) +
                          (end.tv_nsec - start.tv_nsec) / 1000000.0;
    FILE *report = fopen(argv[1], "w");
    if (!report) { perror("fopen"); return 2; }
    int written = fprintf(report, "%.3f %ld\n", milliseconds, usage.ru_maxrss);
    int closed = fclose(report);
    if (written < 0 || closed) return 2;
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 2;
}
