/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * A systems-level project focusing on Linux Process Management
 * and Kernel Interfacing.
 *
 * File: executor.h
 * Purpose: Declarations for the command execution engine.
 *          Handles fork/exec/wait, pipeline execution with pipes,
 *          and I/O redirection via dup2().
 */

#ifndef ASH_EXECUTOR_H
#define ASH_EXECUTOR_H

#include "ash.h"

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_execute_pipeline()
 *
 * Executes a complete pipeline of commands. For a single command, this
 * simply forks and execs. For multi-command pipelines, it creates a chain
 * of pipes connecting stdout of each command to stdin of the next.
 *
 * Pipeline Execution Model:
 *   cmd1 | cmd2 | cmd3
 *   - pipe(fd) creates a unidirectional data channel
 *   - cmd1's stdout -> fd[1] of pipe1
 *   - cmd2's stdin  -> fd[0] of pipe1, stdout -> fd[1] of pipe2
 *   - cmd3's stdin  -> fd[0] of pipe2
 *
 * Parameters:
 *   pipeline - Fully parsed pipeline structure.
 *
 * Returns:
 *   Exit status of the last command in the pipeline, or -1 on error.
 *
 * Memory:
 *   Creates pipe file descriptors that are properly closed in both
 *   parent and child processes to prevent file descriptor leaks.
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_execute_pipeline(ash_pipeline_t *pipeline);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_execute_single()
 *
 * Executes a single command (no pipes). Handles:
 *   - Built-in command detection and dispatch
 *   - fork() + execvp() for external commands
 *   - I/O redirection setup via dup2() in the child process
 *   - Foreground waiting or background job registration
 *
 * Parameters:
 *   cmd - Parsed command structure.
 *
 * Returns:
 *   Exit status of the command, or -1 on error.
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_execute_single(ash_command_t *cmd);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_setup_redirections()
 *
 * Configures file descriptor redirections for a child process using dup2().
 * Called AFTER fork() in the child process, BEFORE execvp().
 *
 * How dup2() works:
 *   dup2(oldfd, newfd) makes newfd a copy of oldfd, closing newfd first
 *   if it was open. After dup2(file_fd, STDOUT_FILENO), any write to
 *   stdout actually writes to the file.
 *
 * Parameters:
 *   cmd - Command with redirection descriptors set.
 *
 * Returns:
 *   0 on success, -1 on error (with errno set).
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_setup_redirections(ash_command_t *cmd);

#endif /* ASH_EXECUTOR_H */
