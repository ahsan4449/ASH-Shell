/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * A systems-level project focusing on Linux Process Management
 * and Kernel Interfacing.
 *
 * File: builtins.h
 * Purpose: Declarations for built-in shell commands.
 *          Built-in commands execute in the shell's own process space
 *          (no fork needed) because they modify shell state directly
 *          (e.g., cd changes the shell's working directory).
 */

#ifndef ASH_BUILTINS_H
#define ASH_BUILTINS_H

#include "ash.h"

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_is_builtin()
 *
 * Checks if a command name corresponds to a built-in command.
 * This must be checked BEFORE fork() so built-ins execute in the
 * parent (shell) process.
 *
 * Parameters:
 *   name - Command name to check.
 *
 * Returns:
 *   1 if the command is a built-in, 0 otherwise.
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_is_builtin(const char *name);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_execute_builtin()
 *
 * Dispatches and executes a built-in command.
 * Supported built-ins:
 *   cd [dir]    - Change directory (uses chdir(), defaults to $HOME)
 *   exit        - Exit the shell (performs cleanup)
 *   help        - Display available commands and usage
 *   jobs        - List background/stopped jobs
 *   fg [%id]    - Bring a job to the foreground
 *   bg [%id]    - Resume a stopped job in the background
 *   ash_top     - Display real-time process information from /proc
 *   history     - Show command history
 *
 * Parameters:
 *   cmd - Parsed command structure with args.
 *
 * Returns:
 *   0 on success, non-zero on failure.
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_execute_builtin(ash_command_t *cmd);

/* Individual built-in implementations */
int ash_builtin_cd(ash_command_t *cmd);
int ash_builtin_exit(ash_command_t *cmd);
int ash_builtin_help(ash_command_t *cmd);
int ash_builtin_jobs(ash_command_t *cmd);
int ash_builtin_fg(ash_command_t *cmd);
int ash_builtin_bg(ash_command_t *cmd);

#endif /* ASH_BUILTINS_H */
