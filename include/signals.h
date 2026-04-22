/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * A systems-level project focusing on Linux Process Management
 * and Kernel Interfacing.
 *
 * File: signals.h
 * Purpose: Declarations for signal handling infrastructure.
 *          Implements custom handlers for SIGINT (Ctrl+C) and
 *          SIGTSTP (Ctrl+Z) to prevent the shell from crashing
 *          and to properly manage child process signals.
 */

#ifndef ASH_SIGNALS_H
#define ASH_SIGNALS_H

#include "ash.h"

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_signals_init()
 *
 * Installs custom signal handlers using sigaction() (POSIX-preferred
 * over the older signal() function, which has undefined behavior on
 * some systems regarding handler reset).
 *
 * Signal Strategy:
 *   SIGINT  (Ctrl+C): If a foreground child is running, forward the
 *                      signal to it. Otherwise, print a new prompt.
 *   SIGTSTP (Ctrl+Z): If a foreground child is running, stop it and
 *                      add it to the job table. Otherwise, ignore.
 *   SIGCHLD:          Reap zombie processes from background jobs.
 *
 * Why sigaction() over signal():
 *   - sigaction() does not reset the handler to SIG_DFL after delivery
 *   - sigaction() allows blocking other signals during handler execution
 *   - sigaction() behavior is fully specified by POSIX
 * ───────────────────────────────────────────────────────────────────────────── */
void ash_signals_init(void);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_sigint_handler()
 *
 * Custom SIGINT handler. Uses only async-signal-safe functions
 * (write() instead of printf(), no malloc/free).
 *
 * Parameters:
 *   sig - Signal number (always SIGINT when called as handler).
 * ───────────────────────────────────────────────────────────────────────────── */
void ash_sigint_handler(int sig);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_sigtstp_handler()
 *
 * Custom SIGTSTP handler. Stops the foreground child process and
 * registers it as a stopped job.
 *
 * Parameters:
 *   sig - Signal number (always SIGTSTP when called as handler).
 * ───────────────────────────────────────────────────────────────────────────── */
void ash_sigtstp_handler(int sig);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_sigchld_handler()
 *
 * Handles SIGCHLD to reap terminated background processes using
 * waitpid() with WNOHANG to avoid blocking.
 *
 * Parameters:
 *   sig - Signal number (always SIGCHLD when called as handler).
 * ───────────────────────────────────────────────────────────────────────────── */
void ash_sigchld_handler(int sig);

#endif /* ASH_SIGNALS_H */
