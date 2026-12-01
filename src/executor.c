#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/fcntl.h>
#include <sys/wait.h>
#include <string.h>
#include <sys/time.h>
#include <signal.h>
#include <errno.h>

#include "parser.h"
#include "jobs.h"
#include "pipeline.h"
#include "wildcards.h"
#include "child_signal_handler.h"

/**
 * @brief Executes a single, simple command in another process
 * @param cmd
 * @param args
 * @param in
 * @param out
 * @param bg
 * @return
 */

int execute_command(char *cmd, char **args, int in, int out, int bg)
{
    struct sigaction sa;
    sa.sa_handler = &handle_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGCHLD, &sa, NULL);

    struct timeval start;
    sigset_t block_mask, old_mask;
    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGCHLD);

    sigprocmask(SIG_BLOCK, &block_mask, &old_mask);
    gettimeofday(&start, NULL);

    pid_t pid = fork();

    if (pid < 0)
    {
        perror("Error: fork failed");
        sigprocmask(SIG_SETMASK, &old_mask, NULL);
        return EXIT_FAILURE;
    }

    if (pid == 0)
    {
        sigprocmask(SIG_SETMASK, &old_mask, NULL);

        if (in != STDIN_FILENO)
        {
            dup2(in, STDIN_FILENO);
            close(in);
        }
        if (out != STDOUT_FILENO)
        {
            dup2(out, STDOUT_FILENO);
            close(out);
        }

        execvp(cmd, args);
        perror("Error: exec failed");
        exit(EXIT_FAILURE);
    }

    if (bg == 0)
    {
        sigprocmask(SIG_SETMASK, &old_mask, NULL);
        waitpid(pid, NULL, 0);

        int status;
        while (waitpid(pid, &status, 0) == -1 && errno == EINTR)
        {
        }
    }
    else
    {
        map_insert(pid, start);
        sigprocmask(SIG_SETMASK, &old_mask, NULL);
        track_background_jobs(pid, args);
    }

    return EXIT_SUCCESS;
}

static int execute_command_starter(struct cmdline *l, char **cmd)
{
    int in = STDIN_FILENO;
    int out = STDOUT_FILENO;

    if (strcmp(cmd[0], "jobs") == 0)
    {
        print_jobs();
        return EXIT_SUCCESS;
    }

    if (l->in)
    {
        in = open(l->in, O_RDONLY);
        if (in < 0)
        {
            perror("Error: there is a problem opening the input file");
            return EXIT_FAILURE;
        }
    }

    if (l->out)
    {
        out = open(l->out, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (out < 0)
        {
            perror("Error: there is a problem opening the output file");
            if (in != STDIN_FILENO)
            {
                close(in);
            }

            return EXIT_FAILURE;
        }
    }

    int result = execute_command(cmd[0], cmd, in, out, l->bg);

    if (in != STDIN_FILENO)
    {
        close(in);
    }

    if (out != STDOUT_FILENO)
    {
        close(out);
    }

    return result;
}

int execute_first_command_only(struct cmdline *l)
{
    for (int i = 0; l->seq[i] != 0; i++)
    {
        char **cmd = l->seq[i];
        return execute_command_starter(l, cmd);
    }
    return EXIT_SUCCESS;
}

int pipe_two_commands(struct cmdline *l)
{
    int pipe_file_descriptor[2];
    if (pipe(pipe_file_descriptor) == -1)
    {
        perror("Error: pipe failed");
        exit(EXIT_FAILURE);
    }

    pid_t pid1 = fork();
    if (pid1 < 0)
    {
        perror("Error: fork 1 failed");
        exit(EXIT_FAILURE);
    }

    char **args1 = l->seq[0];
    if (pid1 == 0)
    {
        dup2(pipe_file_descriptor[1], STDOUT_FILENO);
        close(pipe_file_descriptor[0]);
        close(pipe_file_descriptor[1]);
        execvp(args1[0], args1);
        perror("Error: execvp on command 1 failed");
        exit(EXIT_FAILURE);
    }

    pid_t pid2 = fork();
    if (pid2 < 0)
    {
        perror("Error: fork 2 failed");
        exit(EXIT_FAILURE);
    }

    char **args2 = l->seq[1];
    if (pid2 == 0)
    {
        dup2(pipe_file_descriptor[0], STDIN_FILENO);
        close(pipe_file_descriptor[0]);
        close(pipe_file_descriptor[1]);
        execvp(args2[0], args2);
        perror("Error: execvp on command 2 failed");
        exit(EXIT_FAILURE);
    }

    close(pipe_file_descriptor[0]);
    close(pipe_file_descriptor[1]);

    wait(0);
    wait(0);

    return EXIT_SUCCESS;
}

/**
 * @brief Executes a command pipeline.
 * @param l A pointer to a cmdline structure containing the parsed command.
 * @return 0 on success, or a non-zero value on error.
 */
int execute(struct cmdline *l)
{
    convert_command_line(l);
    // printf("TODO: Execute the command\n");
    //  int i, j;
    if (l->in)
        printf("in: %s\n", l->in);
    if (l->out)
        printf("out: %s\n", l->out);
    if (l->bg)
        printf("background (&)\n");

    int command_count = 0;
    while (l->seq[++command_count] != 0)
    {
    }

    if (command_count >= 2)
    {
        execute_pipeline(l);
    }
    else
    {
        execute_first_command_only(l);
    }

    return EXIT_SUCCESS;
}