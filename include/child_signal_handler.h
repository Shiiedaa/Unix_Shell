#ifndef CHILD_SIGNAL_HANDLER_H
#define CHILD_SIGNAL_HANDLER_H

void map_insert(pid_t pid, struct timeval start);
int map_extract_time(pid_t pid, struct timeval *out_start);
void handle_sigchld(int sig);

#endif