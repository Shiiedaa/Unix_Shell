#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "jobs.h"
#include "utils.h"

// use structs to get all of the same data types together
struct job
{
    pid_t pid;
    char *command;
    struct job *next;
};

// pointer to the head & tail of the linked list of jobs
static struct job *head = NULL;
static struct job *tail = NULL;

// join all the arguments returned from the parser into a single string
static char *build_command_string(char **args)
{
    // calculate total memory needed for the command string
    size_t length = 1;
    for (int i = 0; args[i] != NULL; i++) // goes until NULL is reached
    {
        length += strlen(args[i]) + 1;
    }

    // allocate memory of size "length" and initialize it to an empty string
    char *str = xmalloc(length);
    str[0] = '\0';

    // loop over the arguments again and concatenate them into the command string
    for (int i = 0; args[i] != NULL; i++)
    {
        if (i > 0)
        {
            strcat(str, " ");
        }
        strcat(str, args[i]);
    }

    return str;
}

// track all background jobs by adding them to a linked list
void track_background_jobs(pid_t pid, char **args)
{
    // allocate new node
    struct job *new_job = xmalloc(sizeof(struct job));
    // set the pid and command string for the new job
    new_job->pid = pid;
    new_job->command = build_command_string(args);
    new_job->next = NULL; // new node is the tail so nothing is after it

    // if the list is empty -> set the head and tail to the new job
    if (head == NULL)
    {
        head = new_job;
        tail = new_job;
    }
    else
    {
        // make current tail point to the new one and movee the tail pointer to the new job
        tail->next = new_job;
        tail = new_job;
    }
}
// remove jobs that are terminated
static void remove_finished_jobs(void)
{
    struct job *current = head;
    struct job *prev = NULL;

    // loop through the linked list of jobs
    while (current != NULL)
    {
        int job_status;
        pid_t result = waitpid(current->pid, &job_status, WNOHANG);

        // job hasn't finished yet, move to the next job
        if (result == 0)
        {
            prev = current;
            current = current->next;
        }
        // job has finished, remove it  from the list
        else
        {
            struct job *finished_job = current;
            current = current->next;

            if (prev == NULL) // finished job is the head
            {
                head = current;
            }
            else
            {
                prev->next = current;
            }

            if (finished_job == tail) // finished job is the tail
            {
                tail = prev;
            }

            // free the memory we allocated initially for the command string and the job struct
            free(finished_job->command);
            free(finished_job);
        }
    }
}

// print all the jobs in the linked list
void print_jobs(void)
{
    remove_finished_jobs(); // clean up finished jobs before printing

    struct job *current = head;
    while (current != NULL)
    {
        printf("[%d] %s\n", current->pid, current->command);
        current = current->next;
    }
}