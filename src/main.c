/*
 * ╔══════════════════════════════════════════════════════════════════════════╗
 * ║              ASH Shell - Ahsan Shell                                    ║
 * ║              Developed by Ahsan, NIT Srinagar.                          ║
 * ║                                                                         ║
 * ║  A systems-level project focusing on Linux Process Management           ║
 * ║  and Kernel Interfacing.                                                ║
 * ║                                                                         ║
 * ║  Features:                                                              ║
 * ║    • REPL loop with fork()/execvp() command execution                   ║
 * ║    • I/O Redirection via dup2() file descriptor manipulation            ║
 * ║    • Multi-command piping with proper fd management                     ║
 * ║    • ash_top: Real-time process monitor reading /proc filesystem        ║
 * ║    • Signal handling: SIGINT, SIGTSTP, SIGCHLD                          ║
 * ║    • Job control: background execution, fg, bg commands                 ║
 * ║    • POSIX-compliant design with zero memory leaks                      ║
 * ╚══════════════════════════════════════════════════════════════════════════╝
 *
 * File: main.c
 * Purpose: Entry point. Initializes the shell, installs signal handlers,
 *          and runs the Read-Eval-Print Loop (REPL).
 *
 * Memory Management Strategy:
 *   The REPL uses a stack-allocated input buffer (ASH_MAX_INPUT bytes)
 *   that is reused every iteration. The parser produces command structures
 *   whose string pointers reference into this buffer — no heap allocation
 *   is needed for command arguments. The only heap allocations are:
 *     1. Job command strings (strdup'd, freed when job is removed)
 *     2. Pipe file descriptor arrays (stack-allocated in executor)
 *   This design ensures no memory leaks occur during normal operation.
 */

#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include "../include/ash.h"
#include "../include/parser.h"
#include "../include/executor.h"
#include "../include/builtins.h"
#include "../include/signals.h"
#include "../include/proc_monitor.h"

/* ─────────────────────────────────────────────────────────────────────────────
 * Global Shell State Definitions
 *
 * ash_fg_pid: Tracks the PID of the currently running foreground child.
 *   Declared volatile sig_atomic_t because it is accessed from signal
 *   handlers and the main thread. sig_atomic_t guarantees atomic
 *   read/write operations, and volatile prevents the compiler from
 *   caching its value in a register.
 *
 * ash_jobs: Fixed-size job table. Using a fixed array avoids dynamic
 *   allocation complexity in signal-handler-adjacent code.
 *
 * ash_job_count: Number of active entries in the job table.
 * ───────────────────────────────────────────────────────────────────────────── */
volatile sig_atomic_t ash_fg_pid   = 0;
ash_job_t             ash_jobs[ASH_MAX_JOBS];
int                   ash_job_count = 0;

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_print_banner()
 *
 * Displays the startup banner with shell information.
 * Uses ANSI escape codes for colored output.
 * ───────────────────────────────────────────────────────────────────────────── */
static void ash_print_banner(void)
{
    printf("\n");
    printf(ASH_COLOR_CYAN
           "  ╔══════════════════════════════════════════════════════════╗\n"
           "  ║                                                          ║\n"
           "  ║      █████╗  ███████╗██╗  ██╗                           ║\n"
           "  ║     ██╔══██╗ ██╔════╝██║  ██║                           ║\n"
           "  ║     ███████║ ███████╗███████║                            ║\n"
           "  ║     ██╔══██║ ╚════██║██╔══██║                            ║\n"
           "  ║     ██║  ██║ ███████║██║  ██║                            ║\n"
           "  ║     ╚═╝  ╚═╝ ╚══════╝╚═╝  ╚═╝                          ║\n"
           "  ║                                                          ║\n"
           ASH_COLOR_RESET);
    printf(ASH_COLOR_YELLOW
           "  ║   Ahsan Shell — Systems-Level Process Manager            ║\n"
           ASH_COLOR_RESET);
    printf(ASH_COLOR_DIM
           "  ║   Developed by Ahsan, NIT Srinagar                      ║\n"
           "  ║   Type 'help' for available commands                     ║\n"
           ASH_COLOR_RESET);
    printf(ASH_COLOR_CYAN
           "  ╚══════════════════════════════════════════════════════════╝\n"
           ASH_COLOR_RESET);
    printf("\n");
}

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_build_prompt()
 *
 * Constructs the shell prompt string with the current working directory,
 * username, and hostname. Falls back gracefully if any info is unavailable.
 *
 * Parameters:
 *   prompt - Buffer to write the prompt string into.
 *   size   - Size of the prompt buffer.
 *
 * Memory: Operates entirely on stack-allocated buffers.
 * ───────────────────────────────────────────────────────────────────────────── */
static void ash_build_prompt(char *prompt, size_t size)
{
    char cwd[ASH_PATH_MAX];
    char hostname[256];
    const char *user;
    const char *home;

    /* getcwd() writes the current directory into cwd.
     * Returns NULL on error (buffer too small, etc.) */
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        snprintf(cwd, sizeof(cwd), "???");
    }

    /* Attempt to shorten the path by replacing $HOME with ~ */
    home = getenv("HOME");
    char display_cwd[ASH_PATH_MAX];
    if (home != NULL && strncmp(cwd, home, strlen(home)) == 0) {
        snprintf(display_cwd, sizeof(display_cwd), "~%s", cwd + strlen(home));
    } else {
        snprintf(display_cwd, sizeof(display_cwd), "%s", cwd);
    }

    /* Get username from environment; fallback to "user" */
    user = getenv("USER");
    if (user == NULL) user = "user";

    /* gethostname() is POSIX-compliant */
    if (gethostname(hostname, sizeof(hostname)) != 0) {
        snprintf(hostname, sizeof(hostname), "ash");
    }

    /* Build the prompt: user@host:~/path $ */
    snprintf(prompt, size,
             ASH_COLOR_GREEN "%s" ASH_COLOR_RESET
             "@" ASH_COLOR_CYAN "%s" ASH_COLOR_RESET
             ":" ASH_COLOR_BLUE "%s" ASH_COLOR_RESET
             " " ASH_COLOR_MAGENTA "ASH" ASH_COLOR_RESET
             ASH_COLOR_BOLD " ▶ " ASH_COLOR_RESET,
             user, hostname, display_cwd);
}

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_strip_trailing_whitespace()
 *
 * Removes trailing whitespace (spaces, tabs, newlines) from a string
 * by null-terminating at the first trailing whitespace character.
 *
 * Parameters:
 *   str - Mutable string to modify in-place.
 * ───────────────────────────────────────────────────────────────────────────── */
static void ash_strip_trailing_whitespace(char *str)
{
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }
}

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_check_completed_jobs()
 *
 * Called at the start of each REPL iteration to check for background
 * jobs that have completed since the last prompt. Uses waitpid() with
 * WNOHANG to avoid blocking.
 *
 * Memory: Frees the command_str of completed jobs (heap-allocated
 *         via strdup in the job creation path).
 * ───────────────────────────────────────────────────────────────────────────── */
static void ash_check_completed_jobs(void)
{
    for (int i = 0; i < ash_job_count; i++) {
        if (ash_jobs[i].state == JOB_RUNNING) {
            int status;
            pid_t result = waitpid(ash_jobs[i].pid, &status, WNOHANG);

            if (result > 0) {
                /* Process has terminated */
                printf(ASH_COLOR_GREEN "[%d] Done" ASH_COLOR_RESET
                       "    %s\n",
                       ash_jobs[i].id, ash_jobs[i].command_str);

                /* Free the heap-allocated command string to prevent leaks */
                free(ash_jobs[i].command_str);
                ash_jobs[i].command_str = NULL;

                /* Remove job by shifting remaining entries left.
                 * This maintains contiguous job table without gaps. */
                for (int j = i; j < ash_job_count - 1; j++) {
                    ash_jobs[j] = ash_jobs[j + 1];
                }
                ash_job_count--;
                i--; /* Re-check this index since we shifted */
            }
        }
    }
}

/* ─────────────────────────────────────────────────────────────────────────────
 * main()
 *
 * The REPL (Read-Eval-Print Loop):
 *   1. Print the prompt
 *   2. Read input via fgets() (safe, bounded read)
 *   3. Parse the input into a pipeline structure
 *   4. Execute the pipeline
 *   5. Repeat until exit or EOF
 *
 * fgets() vs. read():
 *   We use fgets() because it handles line buffering and null-termination
 *   automatically. For a production shell, GNU Readline would be preferred
 *   for tab completion and history, but fgets() is POSIX-pure.
 *
 * Return value:
 *   EXIT_SUCCESS (0) on clean exit, EXIT_FAILURE (1) on init error.
 * ───────────────────────────────────────────────────────────────────────────── */
int main(void)
{
    char input[ASH_MAX_INPUT];   /* Stack-allocated, reused each iteration    */
    char prompt[ASH_PROMPT_SIZE];
    ash_pipeline_t pipeline;

    /* Initialize signal handlers before entering the REPL.
     * This ensures Ctrl+C and Ctrl+Z are handled from the very first
     * command, preventing the shell from being killed by user signals. */
    ash_signals_init();

    /* Display the startup banner */
    ash_print_banner();

    /* ─── REPL Loop ─────────────────────────────────────────────────────── */
    for (;;) {
        /* Check for completed background jobs before showing prompt */
        ash_check_completed_jobs();

        /* Build and display the prompt */
        ash_build_prompt(prompt, sizeof(prompt));
        printf("%s", prompt);

        /* Flush stdout to ensure prompt is displayed before blocking read.
         * This is necessary because stdout may be line-buffered and the
         * prompt string doesn't end with '\n'. */
        fflush(stdout);

        /* Read input. fgets() returns NULL on EOF (Ctrl+D) or error.
         * The input buffer is stack-allocated and automatically reused,
         * so no malloc/free is needed in the main loop. */
        if (fgets(input, sizeof(input), stdin) == NULL) {
            /* EOF received (Ctrl+D) — exit gracefully */
            printf("\n" ASH_COLOR_YELLOW "ASH: Goodbye!\n" ASH_COLOR_RESET);
            break;
        }

        /* Remove trailing newline/whitespace from input */
        ash_strip_trailing_whitespace(input);

        /* Skip empty input (user just pressed Enter) */
        if (strlen(input) == 0) {
            continue;
        }

        /* ─── Parse Phase ───────────────────────────────────────────────
         * Zero out the pipeline structure before parsing.
         * memset ensures no stale data from previous iterations
         * leaks into the new parse.
         * ─────────────────────────────────────────────────────────────── */
        memset(&pipeline, 0, sizeof(pipeline));

        if (ash_parse_pipeline(input, &pipeline) != 0) {
            fprintf(stderr, ASH_COLOR_RED
                    "ASH: parse error\n" ASH_COLOR_RESET);
            continue;
        }

        /* ─── Execute Phase ─────────────────────────────────────────────
         * The pipeline structure contains all parsed commands with their
         * arguments, redirections, and background flags. The executor
         * handles fork/exec/wait and pipe setup.
         * ─────────────────────────────────────────────────────────────── */
        ash_execute_pipeline(&pipeline);
    }

    /* ─── Cleanup ───────────────────────────────────────────────────────────
     * Free any remaining job command strings to prevent memory leaks
     * at exit. While the OS would reclaim all memory anyway, explicit
     * cleanup demonstrates proper resource management practice.
     * ─────────────────────────────────────────────────────────────────────── */
    for (int i = 0; i < ash_job_count; i++) {
        if (ash_jobs[i].command_str != NULL) {
            free(ash_jobs[i].command_str);
            ash_jobs[i].command_str = NULL;
        }
    }

    return EXIT_SUCCESS;
}
