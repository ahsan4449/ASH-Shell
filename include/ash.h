/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * A systems-level project focusing on Linux Process Management
 * and Kernel Interfacing.
 *
 * File: ash.h
 * Purpose: Master header file containing shared type definitions,
 *          constants, and common declarations used across all modules.
 */

#ifndef ASH_H
#define ASH_H

/* ─────────────────────────────────────────────────────────────────────────────
 * POSIX Feature Test Macros
 * These must be defined BEFORE any system headers are included to ensure
 * we get access to POSIX-specific functions (e.g., sigaction, kill).
 * _POSIX_C_SOURCE >= 200809L enables POSIX.1-2008 features.
 * _GNU_SOURCE is a superset that also enables GNU extensions we need
 * for certain /proc parsing functions.
 * ───────────────────────────────────────────────────────────────────────────── */
#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <ctype.h>
#include <dirent.h>
#include <time.h>

/* ─────────────────────────────────────────────────────────────────────────────
 * Shell Constants
 * ───────────────────────────────────────────────────────────────────────────── */
#define ASH_MAX_INPUT     4096    /* Maximum characters per input line         */
#define ASH_MAX_ARGS      128     /* Maximum arguments per single command      */
#define ASH_MAX_PIPES     32      /* Maximum number of piped commands          */
#define ASH_MAX_JOBS      64      /* Maximum tracked background/stopped jobs   */
#define ASH_PROMPT_SIZE   512     /* Maximum prompt string length              */
#define ASH_PATH_MAX      4096    /* Maximum filesystem path length            */

/* ─────────────────────────────────────────────────────────────────────────────
 * ANSI Color Codes for Terminal Output
 * Used to create a visually professional and readable shell experience.
 * ───────────────────────────────────────────────────────────────────────────── */
#define ASH_COLOR_RESET   "\033[0m"
#define ASH_COLOR_RED     "\033[1;31m"
#define ASH_COLOR_GREEN   "\033[1;32m"
#define ASH_COLOR_YELLOW  "\033[1;33m"
#define ASH_COLOR_BLUE    "\033[1;34m"
#define ASH_COLOR_MAGENTA "\033[1;35m"
#define ASH_COLOR_CYAN    "\033[1;36m"
#define ASH_COLOR_WHITE   "\033[1;37m"
#define ASH_COLOR_BOLD    "\033[1m"
#define ASH_COLOR_DIM     "\033[2m"

/* ─────────────────────────────────────────────────────────────────────────────
 * Redirection Types
 * Enumerates the possible I/O redirection operations supported by ASH.
 * These map directly to file descriptor manipulation via dup2().
 * ───────────────────────────────────────────────────────────────────────────── */
typedef enum {
    REDIR_NONE = 0,       /* No redirection                                   */
    REDIR_INPUT,          /* <  : Redirect stdin from file                    */
    REDIR_OUTPUT,         /* >  : Redirect stdout to file (truncate)          */
    REDIR_APPEND,         /* >> : Redirect stdout to file (append)            */
    REDIR_ERR_OUTPUT,     /* 2> : Redirect stderr to file (truncate)          */
    REDIR_ERR_APPEND      /* 2>>: Redirect stderr to file (append)            */
} ash_redir_type_t;

/* ─────────────────────────────────────────────────────────────────────────────
 * Redirection Descriptor
 * Holds the type and target filename for a single redirection operation.
 * Memory: The 'filename' field is a pointer into the parsed argument array
 *         and does NOT need separate free() calls.
 * ───────────────────────────────────────────────────────────────────────────── */
typedef struct {
    ash_redir_type_t type;
    char *filename;       /* Target file for redirection (not owned)          */
} ash_redir_t;

/* ─────────────────────────────────────────────────────────────────────────────
 * Command Structure
 * Represents a single command within a pipeline. Each command has its own
 * argument vector, redirection descriptors, and background execution flag.
 *
 * Memory Management:
 *   - 'args' array itself is stack-allocated (fixed size).
 *   - Individual arg strings point into the original input buffer
 *     (which is managed by the REPL loop), so they must NOT be freed here.
 *   - The 'input_redir' and 'output_redir' structs are value types
 *     embedded in the command, no dynamic allocation needed.
 * ───────────────────────────────────────────────────────────────────────────── */
typedef struct {
    char *args[ASH_MAX_ARGS];     /* NULL-terminated argument vector          */
    int   argc;                    /* Number of arguments                     */
    ash_redir_t input_redir;       /* Input redirection descriptor            */
    ash_redir_t output_redir;      /* Output redirection descriptor           */
    ash_redir_t error_redir;       /* Stderr redirection descriptor           */
    int   background;              /* 1 if command should run in background   */
} ash_command_t;

/* ─────────────────────────────────────────────────────────────────────────────
 * Pipeline Structure
 * Represents a full pipeline of commands connected by pipes.
 * Example: "ls -la | grep .c | wc -l" would have num_commands = 3.
 *
 * Memory: The 'commands' array is stack-allocated. Individual command
 *         structures follow the memory rules described above.
 * ───────────────────────────────────────────────────────────────────────────── */
typedef struct {
    ash_command_t commands[ASH_MAX_PIPES]; /* Array of commands in pipeline   */
    int           num_commands;            /* Number of commands in pipeline  */
} ash_pipeline_t;

/* ─────────────────────────────────────────────────────────────────────────────
 * Job State Enumeration
 * Tracks the lifecycle state of background and stopped jobs.
 * ───────────────────────────────────────────────────────────────────────────── */
typedef enum {
    JOB_RUNNING = 0,      /* Process is actively running                      */
    JOB_STOPPED,          /* Process received SIGTSTP (Ctrl+Z)                */
    JOB_DONE              /* Process has terminated                            */
} ash_job_state_t;

/* ─────────────────────────────────────────────────────────────────────────────
 * Job Structure
 * Tracks background and stopped processes for job control.
 *
 * Memory Management:
 *   - 'command_str' is dynamically allocated via strdup() and MUST be
 *     freed when the job is removed from the job table.
 * ───────────────────────────────────────────────────────────────────────────── */
typedef struct {
    int              id;            /* Job ID (1-indexed, user-visible)       */
    pid_t            pid;           /* Process ID of the job                  */
    ash_job_state_t  state;         /* Current state of the job               */
    char            *command_str;   /* Original command string (heap-alloc'd) */
} ash_job_t;

/* ─────────────────────────────────────────────────────────────────────────────
 * Global Shell State
 * Declared as extern here, defined in main.c. This structure holds all
 * mutable state for the shell session.
 * ───────────────────────────────────────────────────────────────────────────── */
extern volatile sig_atomic_t ash_fg_pid;   /* PID of foreground child (0=none)   */
extern ash_job_t             ash_jobs[];    /* Job table                          */
extern int                   ash_job_count; /* Number of active jobs              */

#endif /* ASH_H */
