#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include <errno.h>
#include <sys/time.h>

#define ANSI_COLOR_RESET "\x1b[0m"
#define ANSI_COLOR_BLUE "\x1b[34m"

typedef struct ProcessNode
{
    pid_t pid;
    struct timeval start_time;
    struct ProcessNode *next;
} ProcessNode;

ProcessNode *head = NULL;

void map_insert(pid_t pid, struct timeval start)
{
    ProcessNode *new_node = malloc(sizeof(ProcessNode));
    if (!new_node)
    {
        perror("Malloc failed");
        exit(EXIT_FAILURE);
    }
    new_node->pid = pid;
    new_node->start_time = start;
    new_node->next = head;
    head = new_node;
}

int map_extract_time(pid_t pid, struct timeval *out_start)
{
    ProcessNode *current = head;
    ProcessNode *prev = NULL;

    while (current != NULL)
    {
        if (current->pid == pid)
        {
            *out_start = current->start_time;
            if (prev == NULL)
            {
                head = current->next;
            }
            else
            {
                prev->next = current->next;
            }
            free(current);
            return 1;
        }
        prev = current;
        current = current->next;
    }
    return 0;
}

void handle_sigchld(int sig)
{
    if (sig != SIGCHLD)
    {
        return;
    }

    int saved_errno = errno;
    int status;
    pid_t pid;
    struct timeval end_time;
    gettimeofday(&end_time, NULL);

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0)
    {
        struct timeval start_time;

        if (map_extract_time(pid, &start_time))
        {
            double elapsed = (end_time.tv_sec - start_time.tv_sec) +
                             (end_time.tv_usec - start_time.tv_usec) / 1000000.0;

            printf(ANSI_COLOR_BLUE "Process %d finished in %.6f seconds.\n" ANSI_COLOR_RESET, pid, elapsed);
        }
    }
    errno = saved_errno;
}