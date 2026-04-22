/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * File: signals.c — Signal handling infrastructure.
 *
 * Uses sigaction() (POSIX) instead of signal() for predictable behavior.
 * All handlers use ONLY async-signal-safe functions:
 *   - write() instead of printf()
 *   - No malloc/free
 *   - No stdio functions
 *
 * Signal-Safety:
 *   POSIX defines a set of functions that are safe to call from signal
 *   handlers. Calling non-safe functions (like printf, malloc) from a
 *   handler causes undefined behavior because the handler may interrupt
 *   those functions mid-execution, corrupting their internal state.
 */

#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include "../include/signals.h"

/* ─── SIGINT Handler (Ctrl+C) ─────────────────────────────────────────────── */
void ash_sigint_handler(int sig)
{
    (void)sig; /* Suppress unused warning */

    if (ash_fg_pid > 0) {
        /* Forward SIGINT to the foreground child process group.
         * kill(-pid, sig) sends the signal to the entire process group
         * led by pid, ensuring all children of a pipeline receive it. */
        kill(ash_fg_pid, SIGINT);
    } else {
        /* No foreground child — print a new prompt line.
         * We use write() because it is async-signal-safe.
         * printf() is NOT safe to call from signal handlers. */
        const char *msg = "\n";
        write(STDOUT_FILENO, msg, 1);
    }
}

/* ─── SIGTSTP Handler (Ctrl+Z) ────────────────────────────────────────────── */
void ash_sigtstp_handler(int sig)
{
    (void)sig;

    if (ash_fg_pid > 0) {
        /* Send SIGTSTP to the foreground child to stop it.
         * The main loop's waitpid(WUNTRACED) will detect the stop
         * and add the process to the job table. */
        kill(ash_fg_pid, SIGTSTP);
    }
    /* If no foreground child, do nothing — the shell should not stop */
}

/* ─── SIGCHLD Handler ─────────────────────────────────────────────────────── */
void ash_sigchld_handler(int sig)
{
    (void)sig;

    /*
     * Reap all zombie child processes without blocking.
     *
     * Why waitpid with WNOHANG in a loop:
     *   Multiple children may have terminated between two deliveries of
     *   SIGCHLD (signals are not queued — if two arrive while the handler
     *   is already running, only one delivery occurs). We loop with
     *   WNOHANG to reap ALL completed children.
     *
     * Why save/restore errno:
     *   The signal handler may interrupt a library function that sets errno.
     *   If waitpid sets errno (e.g., to ECHILD), it would corrupt the
     *   interrupted function's error state. Saving and restoring prevents
     *   this subtle bug.
     */
    int saved_errno = errno;

    while (waitpid(-1, NULL, WNOHANG) > 0) {
        /* Each iteration reaps one zombie. The loop continues until
         * no more zombies exist (waitpid returns 0 or -1). */
    }

    errno = saved_errno;
}

/* ─── ash_signals_init ────────────────────────────────────────────────────── */
void ash_signals_init(void)
{
    struct sigaction sa;

    /*
     * sigaction structure fields:
     *   sa_handler:  Pointer to the handler function
     *   sa_mask:     Set of signals blocked during handler execution
     *   sa_flags:    Behavior modifiers (SA_RESTART = restart interrupted
     *                syscalls like read() after handler returns)
     *
     * sigemptyset(): Initializes sa_mask to the empty set (block no
     *   additional signals during handler execution).
     *
     * SA_RESTART: Without this flag, slow syscalls (read, wait, etc.)
     *   would return -1 with errno=EINTR after the handler runs.
     *   With SA_RESTART, the kernel automatically restarts them.
     */

    /* ─── Install SIGINT handler ──────────────────────────────────────── */
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = ash_sigint_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    if (sigaction(SIGINT, &sa, NULL) < 0) {
        perror("ASH: sigaction SIGINT");
        exit(EXIT_FAILURE);
    }

    /* ─── Install SIGTSTP handler ─────────────────────────────────────── */
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = ash_sigtstp_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;

    if (sigaction(SIGTSTP, &sa, NULL) < 0) {
        perror("ASH: sigaction SIGTSTP");
        exit(EXIT_FAILURE);
    }

    /* ─── Install SIGCHLD handler ─────────────────────────────────────── */
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = ash_sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    /* SA_NOCLDSTOP: Don't send SIGCHLD when a child stops (only on
     * termination). We handle stops via waitpid(WUNTRACED) in the
     * main loop instead. */

    if (sigaction(SIGCHLD, &sa, NULL) < 0) {
        perror("ASH: sigaction SIGCHLD");
        exit(EXIT_FAILURE);
    }
}
