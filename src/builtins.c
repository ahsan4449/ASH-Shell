/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * File: builtins.c — Built-in shell commands.
 *
 * Built-ins run in the shell process (no fork) because they modify
 * shell state: cd changes CWD, exit terminates, jobs reads job table.
 */

#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include "../include/builtins.h"
#include "../include/proc_monitor.h"

/* ─── Built-in command name table ─────────────────────────────────────────── */
static const char *builtin_names[] = {
    "cd", "exit", "help", "jobs", "fg", "bg", "ash_top", NULL
};

int ash_is_builtin(const char *name)
{
    if (name == NULL) return 0;
    for (int i = 0; builtin_names[i] != NULL; i++) {
        if (strcmp(name, builtin_names[i]) == 0) return 1;
    }
    return 0;
}

int ash_execute_builtin(ash_command_t *cmd)
{
    if (strcmp(cmd->args[0], "cd") == 0)       return ash_builtin_cd(cmd);
    if (strcmp(cmd->args[0], "exit") == 0)     return ash_builtin_exit(cmd);
    if (strcmp(cmd->args[0], "help") == 0)     return ash_builtin_help(cmd);
    if (strcmp(cmd->args[0], "jobs") == 0)     return ash_builtin_jobs(cmd);
    if (strcmp(cmd->args[0], "fg") == 0)       return ash_builtin_fg(cmd);
    if (strcmp(cmd->args[0], "bg") == 0)       return ash_builtin_bg(cmd);
    if (strcmp(cmd->args[0], "ash_top") == 0)  return ash_top();
    return -1;
}

/* ─── cd: Change directory ────────────────────────────────────────────────── */
int ash_builtin_cd(ash_command_t *cmd)
{
    const char *target;

    if (cmd->argc < 2) {
        /* No argument: go to $HOME (standard shell behavior) */
        target = getenv("HOME");
        if (target == NULL) {
            fprintf(stderr, "ASH: cd: HOME not set\n");
            return -1;
        }
    } else if (strcmp(cmd->args[1], "-") == 0) {
        /* "cd -": go to previous directory ($OLDPWD) */
        target = getenv("OLDPWD");
        if (target == NULL) {
            fprintf(stderr, "ASH: cd: OLDPWD not set\n");
            return -1;
        }
        printf("%s\n", target);
    } else if (strcmp(cmd->args[1], "~") == 0) {
        target = getenv("HOME");
        if (target == NULL) {
            fprintf(stderr, "ASH: cd: HOME not set\n");
            return -1;
        }
    } else {
        target = cmd->args[1];
    }

    /* Save current dir before changing */
    char oldpwd[ASH_PATH_MAX];
    if (getcwd(oldpwd, sizeof(oldpwd)) != NULL) {
        setenv("OLDPWD", oldpwd, 1);
    }

    /* chdir(): POSIX syscall to change the process working directory.
     * This MUST run in the parent shell — if run in a child, only the
     * child's CWD changes, not the shell's. */
    if (chdir(target) != 0) {
        perror("ASH: cd");
        return -1;
    }

    /* Update PWD environment variable */
    char newpwd[ASH_PATH_MAX];
    if (getcwd(newpwd, sizeof(newpwd)) != NULL) {
        setenv("PWD", newpwd, 1);
    }

    return 0;
}

/* ─── exit: Exit the shell ────────────────────────────────────────────────── */
int ash_builtin_exit(ash_command_t *cmd)
{
    int exit_code = 0;

    if (cmd->argc > 1) {
        exit_code = atoi(cmd->args[1]);
    }

    /* Free all job command strings before exiting */
    for (int i = 0; i < ash_job_count; i++) {
        if (ash_jobs[i].command_str != NULL) {
            free(ash_jobs[i].command_str);
            ash_jobs[i].command_str = NULL;
        }
    }

    printf(ASH_COLOR_YELLOW "ASH: Goodbye!\n" ASH_COLOR_RESET);
    exit(exit_code);
    return 0; /* Unreachable, but satisfies compiler */
}

/* ─── help: Display help information ──────────────────────────────────────── */
int ash_builtin_help(ash_command_t *cmd)
{
    (void)cmd; /* Suppress unused parameter warning */

    printf("\n");
    printf(ASH_COLOR_CYAN
        "  ╔══════════════════════════════════════════════════════════╗\n"
        "  ║                   ASH Shell — Help                       ║\n"
        "  ╚══════════════════════════════════════════════════════════╝\n"
        ASH_COLOR_RESET);
    printf("\n");
    printf(ASH_COLOR_BOLD "  Built-in Commands:\n" ASH_COLOR_RESET);
    printf("    " ASH_COLOR_GREEN "cd [dir]"     ASH_COLOR_RESET
           "       Change directory (default: $HOME)\n");
    printf("    " ASH_COLOR_GREEN "exit [code]"  ASH_COLOR_RESET
           "    Exit the shell\n");
    printf("    " ASH_COLOR_GREEN "help"         ASH_COLOR_RESET
           "           Display this help message\n");
    printf("    " ASH_COLOR_GREEN "jobs"         ASH_COLOR_RESET
           "           List background/stopped jobs\n");
    printf("    " ASH_COLOR_GREEN "fg [%%id]"    ASH_COLOR_RESET
           "      Resume job in foreground\n");
    printf("    " ASH_COLOR_GREEN "bg [%%id]"    ASH_COLOR_RESET
           "      Resume stopped job in background\n");
    printf("    " ASH_COLOR_GREEN "ash_top"      ASH_COLOR_RESET
           "        Real-time process monitor\n");
    printf("\n");
    printf(ASH_COLOR_BOLD "  I/O Redirection:\n" ASH_COLOR_RESET);
    printf("    cmd " ASH_COLOR_YELLOW ">"   ASH_COLOR_RESET " file"
           "      Redirect stdout (truncate)\n");
    printf("    cmd " ASH_COLOR_YELLOW ">>"  ASH_COLOR_RESET " file"
           "     Redirect stdout (append)\n");
    printf("    cmd " ASH_COLOR_YELLOW "<"   ASH_COLOR_RESET " file"
           "      Redirect stdin from file\n");
    printf("    cmd " ASH_COLOR_YELLOW "2>"  ASH_COLOR_RESET " file"
           "     Redirect stderr (truncate)\n");
    printf("    cmd " ASH_COLOR_YELLOW "2>>" ASH_COLOR_RESET " file"
           "    Redirect stderr (append)\n");
    printf("\n");
    printf(ASH_COLOR_BOLD "  Piping & Background:\n" ASH_COLOR_RESET);
    printf("    cmd1 " ASH_COLOR_YELLOW "|" ASH_COLOR_RESET " cmd2"
           "     Pipe stdout of cmd1 to stdin of cmd2\n");
    printf("    cmd " ASH_COLOR_YELLOW "&" ASH_COLOR_RESET
           "          Run command in background\n");
    printf("\n");
    printf(ASH_COLOR_BOLD "  Signal Handling:\n" ASH_COLOR_RESET);
    printf("    " ASH_COLOR_YELLOW "Ctrl+C" ASH_COLOR_RESET
           "         Interrupt foreground process\n");
    printf("    " ASH_COLOR_YELLOW "Ctrl+Z" ASH_COLOR_RESET
           "         Stop foreground process\n");
    printf("    " ASH_COLOR_YELLOW "Ctrl+D" ASH_COLOR_RESET
           "         Exit shell (EOF)\n");
    printf("\n");

    return 0;
}

/* ─── jobs: List background/stopped jobs ──────────────────────────────────── */
int ash_builtin_jobs(ash_command_t *cmd)
{
    (void)cmd;

    if (ash_job_count == 0) {
        printf(ASH_COLOR_DIM "  No active jobs\n" ASH_COLOR_RESET);
        return 0;
    }

    printf(ASH_COLOR_BOLD "  %-6s %-10s %-12s %s\n" ASH_COLOR_RESET,
           "ID", "PID", "STATE", "COMMAND");
    printf("  ──────────────────────────────────────\n");

    for (int i = 0; i < ash_job_count; i++) {
        const char *state_str;
        const char *state_color;

        switch (ash_jobs[i].state) {
        case JOB_RUNNING:
            state_str = "Running";
            state_color = ASH_COLOR_GREEN;
            break;
        case JOB_STOPPED:
            state_str = "Stopped";
            state_color = ASH_COLOR_YELLOW;
            break;
        case JOB_DONE:
            state_str = "Done";
            state_color = ASH_COLOR_DIM;
            break;
        default:
            state_str = "Unknown";
            state_color = ASH_COLOR_RED;
        }

        printf("  [%d]   %-10d %s%-12s" ASH_COLOR_RESET " %s\n",
               ash_jobs[i].id, ash_jobs[i].pid,
               state_color, state_str,
               ash_jobs[i].command_str ? ash_jobs[i].command_str : "?");
    }

    return 0;
}

/* ─── fg: Bring job to foreground ─────────────────────────────────────────── */
int ash_builtin_fg(ash_command_t *cmd)
{
    int job_id;
    int found = -1;

    if (ash_job_count == 0) {
        fprintf(stderr, "ASH: fg: no current job\n");
        return -1;
    }

    /* Parse job ID: "fg %1" or "fg 1" or just "fg" (last job) */
    if (cmd->argc < 2) {
        job_id = ash_jobs[ash_job_count - 1].id;
    } else {
        const char *arg = cmd->args[1];
        if (arg[0] == '%') arg++;
        job_id = atoi(arg);
    }

    /* Find the job */
    for (int i = 0; i < ash_job_count; i++) {
        if (ash_jobs[i].id == job_id) {
            found = i;
            break;
        }
    }

    if (found < 0) {
        fprintf(stderr, "ASH: fg: %%%d: no such job\n", job_id);
        return -1;
    }

    printf(ASH_COLOR_GREEN "%s\n" ASH_COLOR_RESET,
           ash_jobs[found].command_str);

    /* Send SIGCONT to resume the process if it was stopped.
     * kill() with SIGCONT is the POSIX way to resume a stopped process. */
    ash_jobs[found].state = JOB_RUNNING;
    kill(ash_jobs[found].pid, SIGCONT);

    /* Wait for it in the foreground */
    ash_fg_pid = ash_jobs[found].pid;
    int status;
    waitpid(ash_jobs[found].pid, &status, WUNTRACED);
    ash_fg_pid = 0;

    if (WIFSTOPPED(status)) {
        ash_jobs[found].state = JOB_STOPPED;
        printf("\n" ASH_COLOR_YELLOW "[%d] Stopped" ASH_COLOR_RESET
               "    %s\n", ash_jobs[found].id, ash_jobs[found].command_str);
    } else {
        /* Job completed — remove from table */
        free(ash_jobs[found].command_str);
        ash_jobs[found].command_str = NULL;
        for (int j = found; j < ash_job_count - 1; j++) {
            ash_jobs[j] = ash_jobs[j + 1];
        }
        ash_job_count--;
    }

    return 0;
}

/* ─── bg: Resume stopped job in background ────────────────────────────────── */
int ash_builtin_bg(ash_command_t *cmd)
{
    int job_id;
    int found = -1;

    if (ash_job_count == 0) {
        fprintf(stderr, "ASH: bg: no current job\n");
        return -1;
    }

    if (cmd->argc < 2) {
        /* Find the most recent stopped job */
        for (int i = ash_job_count - 1; i >= 0; i--) {
            if (ash_jobs[i].state == JOB_STOPPED) {
                found = i;
                break;
            }
        }
        if (found < 0) {
            fprintf(stderr, "ASH: bg: no stopped jobs\n");
            return -1;
        }
    } else {
        const char *arg = cmd->args[1];
        if (arg[0] == '%') arg++;
        job_id = atoi(arg);
        for (int i = 0; i < ash_job_count; i++) {
            if (ash_jobs[i].id == job_id) {
                found = i;
                break;
            }
        }
    }

    if (found < 0) {
        fprintf(stderr, "ASH: bg: job not found\n");
        return -1;
    }

    ash_jobs[found].state = JOB_RUNNING;
    kill(ash_jobs[found].pid, SIGCONT);
    printf(ASH_COLOR_GREEN "[%d] %s &\n" ASH_COLOR_RESET,
           ash_jobs[found].id, ash_jobs[found].command_str);

    return 0;
}
