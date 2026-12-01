#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>

#include "parser.h"
#include "jobs.h"
#include "pipeline.h"
#include "child_signal_handler.h"

// base goal : return success or failure depending on whether all commands in the pipeline were started sucessfully
int execute_pipeline(struct cmdline *l)
{
    int commands_amount = 0;
    while (l->seq[commands_amount] != 0) // Count the number of commands in the pipeline
    {
        commands_amount++;
    }

    int input = STDIN_FILENO;   // starts at keyboard
    int output = STDOUT_FILENO; // starts at screen

    // input redirect in the command line
    if (l->in)
    {
        input = open(l->in, O_RDONLY); // return descriptor number

        // error -> -1
        if (input < 0)
        {
            perror(l->in);
            return EXIT_FAILURE;
        }
    }

    // output redirect in the command line
    if (l->out)
    {
        output = open(l->out, O_WRONLY | O_CREAT | O_TRUNC, 0644); // 0644 -> read/write for owner, read for everyone else

        // error -> -1
        if (output < 0)
        {

            perror(l->out);
            if (input != STDIN_FILENO)
            {
                close(input); // close the input file descriptor if it already opened
            }
            return EXIT_FAILURE;
        }
    }

    // allocate memory for the array of pids
    pid_t *pids = malloc(commands_amount * sizeof(pid_t));
    if (pids == NULL)
    {
        return EXIT_FAILURE;
    }

    // install the SIGCHLD handler so finished background processes get timed and reaped
    struct sigaction sa;
    sa.sa_handler = &handle_sigchld;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGCHLD, &sa, NULL);

    // block SIGCHLD until every child is registered in the timing map, otherwise the handler could run too early
    sigset_t block_mask, old_mask;
    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGCHLD);
    sigprocmask(SIG_BLOCK, &block_mask, &old_mask);

    // start time shared by every process in the pipeline
    struct timeval start;
    gettimeofday(&start, NULL);

    int children_forked = 0;
    int previous_descriptor = input;

    for (int i = 0; i < commands_amount; i++)
    {

        /*
        PS : a stack array is better choice than a heap array here
        because the stack already allocates and frees memory on every loop
        A heap allocation would would add a malloc, a null check and a free() on every
        stage which is kinda useless. its only 8 bytes anyways
        */

        int fd[2] = {-1, -1}; // last command keeps -1 meaning no pipe
        if (i < commands_amount - 1 && pipe(fd) < 0)
        {
            perror("pipe");
            break;
        }

        pid_t pid = fork(); // duplicate running shell
        if (pid < 0)
        {
            perror("fork");
            if (fd[0] != -1)
            {
                close(fd[0]);
            }
            if (fd[1] != -1)
            {
                close(fd[1]);
            }
            break;
        }

        // child process
        if (pid == 0)
        {
            sigprocmask(SIG_SETMASK, &old_mask, NULL);

            // stdin comes from the previous stage, stdout goes to the next pipe or to the final output
            int out_fd = (i < commands_amount - 1) ? fd[1] : output;

            dup2(previous_descriptor, STDIN_FILENO);
            dup2(out_fd, STDOUT_FILENO);

            // close every descriptor that is not stdin/stdout/stderr
            int to_close[] = {previous_descriptor, out_fd, fd[0], fd[1], output};
            for (int k = 0; k < 5; k++)
            {
                if (to_close[k] > STDERR_FILENO)
                {
                    close(to_close[k]);
                }
            }

            execvp(l->seq[i][0], l->seq[i]); // replace the child process with the command to be executed
            perror(l->seq[i][0]);
            _exit(127);
        }

        // parent process (no more in pid == 0)
        pids[children_forked++] = pid;

        // close the copy of the pipe in the parent, the child process has its own copy of the pipe
        // also we check to make sure we dont close stdin, which are not pipes
        if (previous_descriptor != STDIN_FILENO && previous_descriptor != -1)
        {
            close(previous_descriptor);
        }

        // close write end of the pipe in parent
        if (fd[1] != -1)
        {
            close(fd[1]);
        }
        previous_descriptor = fd[0]; // read end -> input for next command
    }

    // close any leftovers
    if (previous_descriptor != STDIN_FILENO && previous_descriptor != -1)
    {
        close(previous_descriptor);
    }
    if (output != STDOUT_FILENO)
    {
        close(output);
    }

    // background jobs-> track all background jobs (managed in jobs.c)
    if (l->bg)
    {
        for (int i = 0; i < children_forked; i++)
        {
            map_insert(pids[i], start); // register start time so the handler can print the elapsed time
            track_background_jobs(pids[i], l->seq[i]);
        }
        sigprocmask(SIG_SETMASK, &old_mask, NULL); // unblock SIGCHLD now that everything is registered
    }

    // foreground jobs -> wait for all children to finish
    else
    {
        sigprocmask(SIG_SETMASK, &old_mask, NULL);
        for (int i = 0; i < children_forked; i++)
        {
            int status;
            while (waitpid(pids[i], &status, 0) == -1 && errno == EINTR)
            {
            }
        }
    }

    int result = (children_forked == commands_amount) ? EXIT_SUCCESS : EXIT_FAILURE;
    free(pids);
    return result;
}