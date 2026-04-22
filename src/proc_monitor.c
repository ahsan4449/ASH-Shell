/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * File: proc_monitor.c — ash_top process monitoring built-in.
 *
 * Reads the Linux /proc pseudo-filesystem to display real-time
 * CPU and memory usage of running processes.
 *
 * /proc Filesystem Overview:
 *   /proc is a virtual filesystem created by the kernel. It contains
 *   no real files on disk — instead, reads are handled by kernel
 *   functions that generate the data on the fly. Key files used:
 *
 *   /proc/stat       - System-wide CPU statistics
 *   /proc/meminfo    - System memory information
 *   /proc/uptime     - System uptime in seconds
 *   /proc/[pid]/stat - Per-process CPU and scheduling info
 *
 * Memory Management:
 *   This module uses stack-allocated arrays for process info storage.
 *   The fixed-size array (ASH_TOP_MAX_PROCS * 2 entries) avoids heap
 *   allocation entirely. FILE* handles are opened and closed within
 *   each function to prevent file descriptor leaks.
 */

#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include "../include/proc_monitor.h"
#include <pwd.h>

/* ─── Comparison function for qsort (sort by CPU% descending) ─────────── */
static int cmp_cpu_desc(const void *a, const void *b)
{
    const ash_proc_info_t *pa = (const ash_proc_info_t *)a;
    const ash_proc_info_t *pb = (const ash_proc_info_t *)b;

    if (pb->cpu_percent > pa->cpu_percent) return 1;
    if (pb->cpu_percent < pa->cpu_percent) return -1;
    return 0;
}

/* ─── ash_get_total_memory ────────────────────────────────────────────────── */
long ash_get_total_memory(void)
{
    FILE *fp;
    char line[256];
    long total_mem = -1;

    /* Open /proc/meminfo — contains memory statistics.
     * First line: "MemTotal:     XXXXX kB" */
    fp = fopen("/proc/meminfo", "r");
    if (fp == NULL) return -1;

    while (fgets(line, sizeof(line), fp) != NULL) {
        if (strncmp(line, "MemTotal:", 9) == 0) {
            sscanf(line + 9, " %ld", &total_mem);
            break;
        }
    }

    fclose(fp); /* Always close to prevent fd leak */
    return total_mem;
}

/* ─── ash_get_system_uptime ───────────────────────────────────────────────── */
double ash_get_system_uptime(void)
{
    FILE *fp;
    double uptime = -1.0;

    /* /proc/uptime format: "uptime_seconds idle_seconds" */
    fp = fopen("/proc/uptime", "r");
    if (fp == NULL) return -1.0;

    if (fscanf(fp, "%lf", &uptime) != 1) {
        uptime = -1.0;
    }

    fclose(fp);
    return uptime;
}

/* ─── ash_read_proc_stat ──────────────────────────────────────────────────── */
int ash_read_proc_stat(pid_t pid, ash_proc_info_t *info)
{
    char path[ASH_PATH_MAX];
    FILE *fp;

    if (info == NULL) return -1;
    memset(info, 0, sizeof(ash_proc_info_t));

    /*
     * Build path to /proc/[pid]/stat.
     * This file contains space-separated fields — see man 5 proc.
     *
     * Format (relevant fields):
     *   1: pid             14: utime (user ticks)
     *   2: (comm)          15: stime (kernel ticks)
     *   3: state           23: vsize (virtual mem bytes)
     *   4-13: various      24: rss (pages)
     */
    snprintf(path, sizeof(path), "/proc/%d/stat", pid);

    fp = fopen(path, "r");
    if (fp == NULL) return -1;

    /* Read the entire stat line. We need to handle the comm field
     * specially because it's enclosed in parentheses and may contain
     * spaces (e.g., "(Web Content)"). */
    char stat_buf[2048];
    if (fgets(stat_buf, sizeof(stat_buf), fp) == NULL) {
        fclose(fp);
        return -1;
    }
    fclose(fp);

    /* Find the comm field by locating '(' and ')' */
    char *comm_start = strchr(stat_buf, '(');
    char *comm_end = strrchr(stat_buf, ')');

    if (comm_start == NULL || comm_end == NULL || comm_end <= comm_start) {
        return -1;
    }

    /* Extract the process name (between parentheses) */
    size_t name_len = (size_t)(comm_end - comm_start - 1);
    if (name_len >= sizeof(info->name)) {
        name_len = sizeof(info->name) - 1;
    }
    strncpy(info->name, comm_start + 1, name_len);
    info->name[name_len] = '\0';

    /* Parse fields after the closing parenthesis.
     * We skip field 1 (pid) and field 2 (comm) since we extracted them.
     * Fields after ')' start with field 3 (state). */
    char state;
    unsigned long utime, stime, vsize;
    long rss;

    /* Parse: state(3), then skip fields 4-13, then utime(14), stime(15),
     * skip 16-22, then vsize(23), rss(24) */
    int matched = sscanf(comm_end + 2,
        "%c "                       /* 3: state */
        "%*d %*d %*d %*d %*d "      /* 4-8: ppid, pgrp, session, tty, tpgid */
        "%*u %*lu %*lu %*lu %*lu "  /* 9-13: flags, minflt, cminflt, majflt, cmajflt */
        "%lu %lu "                  /* 14-15: utime, stime */
        "%*ld %*ld %*ld %*ld "      /* 16-19: cutime, cstime, priority, nice */
        "%*ld %*ld "                /* 20-21: num_threads, itrealvalue */
        "%*llu "                    /* 22: starttime */
        "%lu %ld",                  /* 23-24: vsize, rss */
        &state, &utime, &stime, &vsize, &rss);

    if (matched < 5) {
        return -1;
    }

    info->pid = pid;
    info->state = state;
    info->utime = utime;
    info->stime = stime;
    info->vsize = vsize;
    info->rss = rss;

    /* Try to get owner from /proc/[pid]/status (Uid field) */
    snprintf(path, sizeof(path), "/proc/%d/status", pid);
    fp = fopen(path, "r");
    if (fp != NULL) {
        char line[256];
        while (fgets(line, sizeof(line), fp) != NULL) {
            if (strncmp(line, "Uid:", 4) == 0) {
                uid_t uid;
                if (sscanf(line + 4, " %u", &uid) == 1) {
                    struct passwd *pw = getpwuid(uid);
                    if (pw != NULL) {
                        strncpy(info->user, pw->pw_name,
                                sizeof(info->user) - 1);
                    } else {
                        snprintf(info->user, sizeof(info->user), "%u", uid);
                    }
                }
                break;
            }
        }
        fclose(fp);
    }

    if (info->user[0] == '\0') {
        strncpy(info->user, "?", sizeof(info->user) - 1);
    }

    return 0;
}

/* ─── ash_top ─────────────────────────────────────────────────────────────── */
int ash_top(void)
{
    DIR *proc_dir;
    struct dirent *entry;
    ash_proc_info_t procs[ASH_TOP_MAX_PROCS * 2]; /* Over-allocate for sorting */
    int proc_count = 0;
    long total_mem;
    long hz;
    double uptime;
    long page_size;

    /* Get system configuration values.
     * sysconf(_SC_CLK_TCK): clock ticks per second (usually 100).
     *   CPU times in /proc/[pid]/stat are in these ticks.
     * sysconf(_SC_PAGESIZE): memory page size in bytes (usually 4096).
     *   RSS in /proc/[pid]/stat is in pages. */
    hz = sysconf(_SC_CLK_TCK);
    if (hz <= 0) hz = 100; /* Fallback to common default */

    page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0) page_size = 4096;

    total_mem = ash_get_total_memory();
    uptime = ash_get_system_uptime();

    if (total_mem < 0 || uptime < 0) {
        fprintf(stderr, ASH_COLOR_RED
                "ASH: ash_top: cannot read /proc — "
                "are you on Linux?\n" ASH_COLOR_RESET);
        return -1;
    }

    /* Open /proc directory to iterate over process entries.
     * Each numeric directory name corresponds to a PID. */
    proc_dir = opendir("/proc");
    if (proc_dir == NULL) {
        perror("ASH: opendir /proc");
        return -1;
    }

    while ((entry = readdir(proc_dir)) != NULL &&
           proc_count < ASH_TOP_MAX_PROCS * 2) {
        /* Skip non-numeric entries (they're not PIDs) */
        if (!isdigit((unsigned char)entry->d_name[0])) {
            continue;
        }

        pid_t pid = (pid_t)atoi(entry->d_name);

        if (ash_read_proc_stat(pid, &procs[proc_count]) == 0) {
            /* Calculate CPU percentage.
             * Formula: cpu% = ((utime + stime) / hz) / uptime * 100
             * This gives the total CPU time as a fraction of wall time. */
            double total_time = (double)(procs[proc_count].utime +
                                         procs[proc_count].stime) / hz;
            procs[proc_count].cpu_percent = (total_time / uptime) * 100.0;

            /* Calculate memory percentage.
             * RSS is in pages — convert to kB and compare to total_mem.
             * total_mem from /proc/meminfo is already in kB. */
            double rss_kb = (double)procs[proc_count].rss *
                            page_size / 1024.0;
            procs[proc_count].mem_percent =
                (rss_kb / (double)total_mem) * 100.0;

            proc_count++;
        }
    }

    closedir(proc_dir); /* Close directory handle to prevent fd leak */

    /* Sort by CPU usage (descending) using qsort */
    qsort(procs, (size_t)proc_count, sizeof(ash_proc_info_t), cmp_cpu_desc);

    /* ─── Display Header ──────────────────────────────────────────────── */
    printf("\n");
    printf(ASH_COLOR_CYAN
        "  ╔══════════════════════════════════════════════════════════════════════╗\n"
        "  ║                     ASH Process Monitor (ash_top)                    ║\n"
        "  ╚══════════════════════════════════════════════════════════════════════╝\n"
        ASH_COLOR_RESET);

    /* System summary */
    int uptime_hrs = (int)(uptime / 3600);
    int uptime_min = (int)((uptime - uptime_hrs * 3600) / 60);

    printf(ASH_COLOR_BOLD "\n  System Uptime: " ASH_COLOR_RESET
           "%dh %dm  |  "
           ASH_COLOR_BOLD "Total Memory: " ASH_COLOR_RESET
           "%ld MB  |  "
           ASH_COLOR_BOLD "Processes: " ASH_COLOR_RESET
           "%d\n\n",
           uptime_hrs, uptime_min,
           total_mem / 1024,
           proc_count);

    /* Table header */
    printf(ASH_COLOR_BOLD
           "  %-8s %-12s %-6s %-8s %-8s %-12s %-12s %s\n"
           ASH_COLOR_RESET,
           "PID", "USER", "STATE", "CPU%", "MEM%",
           "VIRT(MB)", "RES(KB)", "COMMAND");
    printf("  "
           "──────── ──────────── ────── ──────── ──────── "
           "──────────── ──────────── ────────────────\n");

    /* Display top processes */
    int display_count = (proc_count < ASH_TOP_MAX_PROCS) ?
                         proc_count : ASH_TOP_MAX_PROCS;

    for (int i = 0; i < display_count; i++) {
        /* Color-code by state */
        const char *state_color;
        switch (procs[i].state) {
        case 'R': state_color = ASH_COLOR_GREEN;  break; /* Running    */
        case 'S': state_color = ASH_COLOR_BLUE;   break; /* Sleeping   */
        case 'D': state_color = ASH_COLOR_RED;    break; /* Disk sleep */
        case 'Z': state_color = ASH_COLOR_RED;    break; /* Zombie     */
        case 'T': state_color = ASH_COLOR_YELLOW; break; /* Stopped    */
        default:  state_color = ASH_COLOR_DIM;    break;
        }

        /* Color CPU% red if high usage */
        const char *cpu_color = (procs[i].cpu_percent > 50.0) ?
                                 ASH_COLOR_RED :
                                 (procs[i].cpu_percent > 10.0) ?
                                 ASH_COLOR_YELLOW : ASH_COLOR_RESET;

        double virt_mb = (double)procs[i].vsize / (1024.0 * 1024.0);
        double res_kb  = (double)procs[i].rss * page_size / 1024.0;

        printf("  %-8d %-12s %s%-6c" ASH_COLOR_RESET
               " %s%-7.1f" ASH_COLOR_RESET
               "  %-7.1f  %-11.1f  %-11.0f  %s\n",
               procs[i].pid,
               procs[i].user,
               state_color, procs[i].state,
               cpu_color, procs[i].cpu_percent,
               procs[i].mem_percent,
               virt_mb,
               res_kb,
               procs[i].name);
    }

    printf("\n" ASH_COLOR_DIM
           "  [R]=Running [S]=Sleeping [D]=Disk Wait "
           "[Z]=Zombie [T]=Stopped\n"
           ASH_COLOR_RESET "\n");

    return 0;
}
