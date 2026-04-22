/*
 * ASH Shell - Developed by Ahsan, NIT Srinagar.
 * A systems-level project focusing on Linux Process Management
 * and Kernel Interfacing.
 *
 * File: proc_monitor.h
 * Purpose: Declarations for the ash_top process monitoring built-in.
 *          Reads directly from the Linux /proc pseudo-filesystem to
 *          gather real-time CPU and memory usage information.
 */

#ifndef ASH_PROC_MONITOR_H
#define ASH_PROC_MONITOR_H

#include "ash.h"

/* ─────────────────────────────────────────────────────────────────────────────
 * Maximum number of processes to display in ash_top output.
 * ───────────────────────────────────────────────────────────────────────────── */
#define ASH_TOP_MAX_PROCS 30

/* ─────────────────────────────────────────────────────────────────────────────
 * Process Information Structure
 * Stores parsed data from /proc/[pid]/stat and /proc/[pid]/status.
 *
 * /proc/[pid]/stat fields (man 5 proc):
 *   Field 1:  pid       - Process ID
 *   Field 2:  comm      - Executable filename (in parentheses)
 *   Field 3:  state     - Process state (R/S/D/Z/T/t/W/X/x/K/P)
 *   Field 14: utime     - CPU time in user mode (clock ticks)
 *   Field 15: stime     - CPU time in kernel mode (clock ticks)
 *   Field 23: vsize     - Virtual memory size in bytes
 *   Field 24: rss       - Resident Set Size in pages
 *
 * /proc/[pid]/status provides human-readable versions:
 *   VmRSS:   Physical memory usage in kB
 *   Name:    Process name
 *
 * Memory: All strings are stored in fixed-size buffers within the
 *         struct — no dynamic allocation needed.
 * ───────────────────────────────────────────────────────────────────────────── */
typedef struct {
    pid_t  pid;                /* Process ID                                  */
    char   name[256];          /* Process name from /proc/[pid]/stat          */
    char   state;              /* Single-char process state                   */
    unsigned long utime;       /* User-mode CPU ticks                         */
    unsigned long stime;       /* Kernel-mode CPU ticks                       */
    unsigned long vsize;       /* Virtual memory size (bytes)                 */
    long   rss;                /* Resident set size (pages)                   */
    double cpu_percent;        /* Calculated CPU usage percentage             */
    double mem_percent;        /* Calculated memory usage percentage          */
    char   user[64];           /* Owner username                              */
} ash_proc_info_t;

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_top()
 *
 * Main entry point for the ash_top built-in command.
 * Reads /proc entries, calculates CPU and memory usage, sorts by
 * CPU usage, and displays a formatted table.
 *
 * Workflow:
 *   1. Read /proc/stat for total system CPU time
 *   2. Read /proc/meminfo for total system memory
 *   3. Iterate /proc/[pid]/ directories for each process
 *   4. Parse /proc/[pid]/stat for per-process CPU and memory data
 *   5. Calculate percentages and sort
 *   6. Display top ASH_TOP_MAX_PROCS processes
 *
 * Returns:
 *   0 on success, -1 on error (e.g., /proc not accessible).
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_top(void);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_read_proc_stat()
 *
 * Reads /proc/[pid]/stat to populate a process info structure.
 *
 * Parameters:
 *   pid  - Process ID to read information for.
 *   info - Output structure to populate.
 *
 * Returns:
 *   0 on success, -1 if the process cannot be read (permission denied
 *   or process terminated between directory listing and read).
 * ───────────────────────────────────────────────────────────────────────────── */
int ash_read_proc_stat(pid_t pid, ash_proc_info_t *info);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_get_total_memory()
 *
 * Reads /proc/meminfo to obtain total system memory in kB.
 *
 * Returns:
 *   Total memory in kB, or -1 on error.
 * ───────────────────────────────────────────────────────────────────────────── */
long ash_get_total_memory(void);

/* ─────────────────────────────────────────────────────────────────────────────
 * ash_get_system_uptime()
 *
 * Reads /proc/uptime to get system uptime in seconds.
 *
 * Returns:
 *   Uptime in seconds (as double), or -1.0 on error.
 * ───────────────────────────────────────────────────────────────────────────── */
double ash_get_system_uptime(void);

#endif /* ASH_PROC_MONITOR_H */
