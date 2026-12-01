# Unix Shell in C

A command-line shell for Unix written in C. It runs programs in the foreground or background, tracks background jobs, supports input/output redirection and pipelines of any length, reports how long background processes ran, and expands wildcards and environment variables.

Built for **COEN 346 (Operating Systems)** at Concordia University, Fall 2026, as a two-person team project. Authors are listed in [AUTHORS.txt](AUTHORS.txt).

## Features

- **Command execution**: runs any installed program with `fork()`, `execvp()` and `waitpid()`. A trailing `&` runs the command in the background and returns the prompt immediately.
- **Job listing**: the built-in `jobs` command prints the PID and command line of each background process still running. Finished processes are removed from the list first.
- **Redirection**: `cmd < input.txt` and `cmd > output.txt`, implemented with `open()` and `dup2()`. An existing output file is truncated before writing.
- **Pipelines**: chains of any length, such as `cat records.txt | sort | uniq`. The input file feeds the first command and the output file receives the result of the last one. Pipelines can run in the background.
- **Background timing**: when a background process finishes, the shell prints its computation time in blue right away, using a `SIGCHLD` handler (`sigaction`, `waitpid`, `clock_gettime`). Every process of a background pipeline reports its own time.
- **Wildcards and variables**: `*`, `[]`, `~` and environment variables such as `$PWD` are expanded before execution with `wordexp()`. Command substitution is disabled (`WRDE_NOCMD`), and a word that fails to expand is passed through unchanged.
- **Exit**: type `exit` to leave the shell.

## Build and run

Requires `gcc` and `make` on Linux.

```bash
make
./bin/unix_shell
```

## Usage examples

```text
echo coen346
echo coen346 > out.txt
sort < records.txt
cat records.txt | sort | uniq
cat contacts.txt | sort -k2 | uniq > contact_list.txt
ls -l | awk '{ print $9,$3,$4 }'
ls ~/t* $PWD/toto
```

Background jobs and timing:

```text
myshell> sleep 5 &
myshell> jobs
[12345] sleep 5
[SIGCHLD Handler] Process 12345 finished in 5.002113 seconds.
```

## Project structure



Each source file has a matching header.

## Implementation notes

- **Job list**: a singly linked list with head and tail pointers. `jobs` removes finished entries by calling `waitpid(pid, ..., WNOHANG)` on each one.
- **Timing**: a second linked list maps each background PID to its start time. `SIGCHLD` is blocked around `fork()` so the start time is always registered before the handler can run.
- **Pipelines**: each stage gets its own `fork()`, and each child closes every unused pipe and file descriptor before `execvp()`, so readers see end-of-file correctly. The shell waits on every stage for foreground pipelines.
- **Expansion**: each word of each command is passed through `wordexp()` and the results replace the original words in the argument list.
