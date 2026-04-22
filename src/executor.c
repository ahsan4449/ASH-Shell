/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * File: executor.c — Command execution engine.
 *
 * Implements fork/exec/wait, pipeline execution with pipe(),
 * and I/O redirection via dup2().
 *
 * Key OS Concepts:
 *   fork():   Creates a child process (exact copy of parent).
 *             Returns 0 in child, child PID in parent, -1 on error.
 *   execvp(): Replaces the child's memory image with a new program.
 *             The 'p' means it searches PATH for the executable.
 *   wait():   Parent blocks until child terminates, reaping its exit status.
 *   pipe():   Creates a unidirectional data channel [read_end, write_end].
 *   dup2():   Duplicates a file descriptor onto another (e.g., file -> stdout).
 */

#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include "../include/executor.h"
#include "../include/builtins.h"
#include "../include/proc_monitor.h"

/* ─── ash_setup_redirections ──────────────────────────────────────────────── */
int ash_setup_redirections(ash_command_t *cmd)
{
    int fd;

    /* Input redirection: open file and dup2 onto stdin (fd 0) */
    if (cmd->input_redir.type == REDIR_INPUT) {
        fd = open(cmd->input_redir.filename, O_RDONLY);
        if (fd < 0) {
            perror("ASH: input redirect");
            return -1;
        }
        /* dup2(fd, STDIN_FILENO): makes STDIN point to the opened file.
         * After this, any read from stdin reads from the file instead. */
        if (dup2(fd, STDIN_FILENO) < 0) {
            perror("ASH: dup2 stdin");
            close(fd);
            return -1;
        }
        close(fd); /* Close original fd; stdin now holds a copy */
    }

    /* Output redirection (truncate or append) */
    if (cmd->output_redir.type == REDIR_OUTPUT) {
        /* O_WRONLY: write-only, O_CREAT: create if absent,
         * O_TRUNC: truncate to zero length if exists.
         * 0644: owner rw, group r, others r. */
        fd = open(cmd->output_redir.filename,
                  O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) { perror("ASH: output redirect"); return -1; }
        if (dup2(fd, STDOUT_FILENO) < 0) {
            perror("ASH: dup2 stdout"); close(fd); return -1;
        }
        close(fd);
    } else if (cmd->output_redir.type == REDIR_APPEND) {
        fd = open(cmd->output_redir.filename,
                  O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd < 0) { perror("ASH: output redirect"); return -1; }
        if (dup2(fd, STDOUT_FILENO) < 0) {
            perror("ASH: dup2 stdout"); close(fd); return -1;
        }
        close(fd);
    }

    /* Stderr redirection */
    if (cmd->error_redir.type == REDIR_ERR_OUTPUT) {
        fd = open(cmd->error_redir.filename,
                  O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) { perror("ASH: stderr redirect"); return -1; }
        if (dup2(fd, STDERR_FILENO) < 0) {
            perror("ASH: dup2 stderr"); close(fd); return -1;
        }
        close(fd);
    } else if (cmd->error_redir.type == REDIR_ERR_APPEND) {
        fd = open(cmd->error_redir.filename,
                  O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (fd < 0) { perror("ASH: stderr redirect"); return -1; }
        if (dup2(fd, STDERR_FILENO) < 0) {
            perror("ASH: dup2 stderr"); close(fd); return -1;
        }
        close(fd);
    }

    return 0;
}

/* ─── ash_execute_single ──────────────────────────────────────────────────── */
int ash_execute_single(ash_command_t *cmd)
{
    pid_t pid;
    int status;

    if (cmd == NULL || cmd->argc == 0) return -1;

    /* Check for built-in commands first (must run in parent process) */
    if (ash_is_builtin(cmd->args[0])) {
        return ash_execute_builtin(cmd);
    }

    /* Fork a child process. After fork():
     *   - Parent: pid = child's PID (positive)
     *   - Child:  pid = 0
     *   - Error:  pid = -1 */
    pid = fork();

    if (pid < 0) {
        perror("ASH: fork");
        return -1;
    }

    if (pid == 0) {
        /* ═══ CHILD PROCESS ═══════════════════════════════════════════════
         * Reset signal handlers to default for the child.
         * The child should terminate normally on SIGINT/SIGTSTP,
         * not use the shell's custom handlers. */
        signal(SIGINT, SIG_DFL);
        signal(SIGTSTP, SIG_DFL);
        signal(SIGCHLD, SIG_DFL);

        /* Apply I/O redirections before exec */
        if (ash_setup_redirections(cmd) != 0) {
            _exit(EXIT_FAILURE);
        }

        /* execvp() replaces the child process image with the new program.
         * The 'v' = vector (array of args), 'p' = search PATH.
         * On success, execvp never returns. On failure, we get here. */
        execvp(cmd->args[0], cmd->args);

        /* If we reach here, execvp failed */
        fprintf(stderr, ASH_COLOR_RED "ASH: command not found: %s\n"
                ASH_COLOR_RESET, cmd->args[0]);
        _exit(127); /* Convention: 127 = command not found */
    }

    /* ═══ PARENT PROCESS ═══════════════════════════════════════════════── */
    if (cmd->background) {
        /* Background execution: register job and don't wait */
        if (ash_job_count < ASH_MAX_JOBS) {
            ash_jobs[ash_job_count].id = ash_job_count + 1;
            ash_jobs[ash_job_count].pid = pid;
            ash_jobs[ash_job_count].state = JOB_RUNNING;
            /* strdup: heap-allocates a copy of the command string.
             * This is freed in ash_check_completed_jobs() or cleanup. */
            ash_jobs[ash_job_count].command_str = strdup(cmd->args[0]);
            ash_job_count++;
            printf(ASH_COLOR_GREEN "[%d] %d\n" ASH_COLOR_RESET,
                   ash_job_count, pid);
        }
        return 0;
    }

    /* Foreground execution: set ash_fg_pid so signal handlers know
     * which process to forward signals to */
    ash_fg_pid = pid;

    /* waitpid(): blocks until the child changes state.
     * WUNTRACED: also return if child is stopped (SIGTSTP). */
    do {
        waitpid(pid, &status, WUNTRACED);
    } while (!WIFEXITED(status) && !WIFSIGNALED(status) &&
             !WIFSTOPPED(status));

    /* If child was stopped (Ctrl+Z), add it to the job table */
    if (WIFSTOPPED(status)) {
        if (ash_job_count < ASH_MAX_JOBS) {
            ash_jobs[ash_job_count].id = ash_job_count + 1;
            ash_jobs[ash_job_count].pid = pid;
            ash_jobs[ash_job_count].state = JOB_STOPPED;
            ash_jobs[ash_job_count].command_str = strdup(cmd->args[0]);
            ash_job_count++;
            printf("\n" ASH_COLOR_YELLOW "[%d] Stopped" ASH_COLOR_RESET
                   "    %s\n", ash_job_count, cmd->args[0]);
        }
    }

    /* Clear foreground PID */
    ash_fg_pid = 0;

    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* ─── ash_execute_pipeline ────────────────────────────────────────────────── */
int ash_execute_pipeline(ash_pipeline_t *pipeline)
{
    int i;
    int status = 0;
    int num = pipeline->num_commands;

    if (num == 0) return -1;

    /* Single command: no pipes needed */
    if (num == 1) {
        return ash_execute_single(&pipeline->commands[0]);
    }

    /*
     * Multi-command pipeline: create (num-1) pipes.
     *
     * Pipe Layout for "cmd1 | cmd2 | cmd3":
     *   pipe[0]: connects cmd1 stdout -> cmd2 stdin
     *   pipe[1]: connects cmd2 stdout -> cmd3 stdin
     *
     *   pipes[i][0] = read end
     *   pipes[i][1] = write end
     *
     * CRITICAL: All pipe fds must be closed in both parent and children
     * to prevent fd leaks and ensure proper EOF signaling.
     */
    int pipes[ASH_MAX_PIPES - 1][2];

    /* Create all pipes before forking */
    for (i = 0; i < num - 1; i++) {
        if (pipe(pipes[i]) < 0) {
            perror("ASH: pipe");
            return -1;
        }
    }

    /* Fork each command in the pipeline */
    pid_t pids[ASH_MAX_PIPES];

    for (i = 0; i < num; i++) {
        pids[i] = fork();

        if (pids[i] < 0) {
            perror("ASH: fork");
            return -1;
        }

        if (pids[i] == 0) {
            /* ═══ CHILD PROCESS ═══════════════════════════════════════════ */
            signal(SIGINT, SIG_DFL);
            signal(SIGTSTP, SIG_DFL);

            /* Connect stdin from previous pipe (if not first command) */
            if (i > 0) {
                dup2(pipes[i - 1][0], STDIN_FILENO);
            }

            /* Connect stdout to next pipe (if not last command) */
            if (i < num - 1) {
                dup2(pipes[i][1], STDOUT_FILENO);
            }

            /* CRITICAL: Close ALL pipe fds in the child.
             * Each child inherits copies of all pipe fds. If we don't
             * close them, the read end won't see EOF because there are
             * still open write ends held by other processes. */
            for (int j = 0; j < num - 1; j++) {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            /* Apply any per-command redirections */
            if (ash_setup_redirections(&pipeline->commands[i]) != 0) {
                _exit(EXIT_FAILURE);
            }

            /* Execute the command */
            execvp(pipeline->commands[i].args[0],
                   pipeline->commands[i].args);

            fprintf(stderr, "ASH: command not found: %s\n",
                    pipeline->commands[i].args[0]);
            _exit(127);
        }
    }

    /* ═══ PARENT PROCESS ═══════════════════════════════════════════════────
     * Close ALL pipe fds in the parent. The parent doesn't read/write
     * through the pipes — only the children do. Failing to close these
     * would cause children to hang waiting for EOF. */
    for (i = 0; i < num - 1; i++) {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }

    /* Wait for all children in the pipeline */
    for (i = 0; i < num; i++) {
        waitpid(pids[i], &status, 0);
    }

    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
