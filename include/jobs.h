#ifndef JOBS_H
#define JOBS_H

#include <sys/types.h>

void track_background_jobs(pid_t pid, char **args);
void print_jobs(void);

#endif