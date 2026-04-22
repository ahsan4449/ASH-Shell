# ASH Shell — Ahsan Shell

> **A systems-level project focusing on Linux Process Management and Kernel Interfacing.**
>
> Developed by **Ahsan**, NIT Srinagar.

---

## Features

| Feature | Description |
|---------|-------------|
| **Core REPL** | Robust Read-Eval-Print Loop using `fork()` + `execvp()` |
| **I/O Redirection** | `<`, `>`, `>>`, `2>`, `2>>` via `dup2()` file descriptor manipulation |
| **Multi-Pipe** | Chain unlimited commands: `cmd1 \| cmd2 \| cmd3 \| ...` |
| **ash_top** | Real-time process monitor reading `/proc` filesystem |
| **Signal Handling** | Custom `SIGINT`, `SIGTSTP`, `SIGCHLD` via `sigaction()` |
| **Job Control** | Background execution (`&`), `jobs`, `fg`, `bg` |
| **POSIX Compliant** | C11/POSIX.1-2008 with zero memory leaks |

---

## Building

```bash
# Release build (optimized)
make

# Debug build (with AddressSanitizer + UBSan)
make debug

# Clean build artifacts
make clean
```

## Running

```bash
./bin/ash
```

## Installation

```bash
# Install system-wide
sudo make install

# Uninstall
sudo make uninstall
```

---

## Architecture

```
ASH/
├── Makefile              # Build system with debug/release/install targets
├── README.md             # This file
├── include/
│   ├── ash.h             # Master header: types, constants, global state
│   ├── parser.h          # Command parser declarations
│   ├── executor.h        # Execution engine declarations
│   ├── builtins.h        # Built-in command declarations
│   ├── signals.h         # Signal handler declarations
│   └── proc_monitor.h    # /proc monitor declarations
└── src/
    ├── main.c            # Entry point, REPL loop, prompt builder
    ├── parser.c          # Tokenizer with pipe/redirect/background parsing
    ├── executor.c        # fork/exec/wait, pipe chains, dup2 redirection
    ├── builtins.c        # cd, exit, help, jobs, fg, bg implementations
    ├── signals.c         # sigaction-based SIGINT/SIGTSTP/SIGCHLD handlers
    └── proc_monitor.c    # /proc reader for ash_top process monitor
```

---

## Key OS Concepts Demonstrated

### Process Creation: `fork()` + `execvp()`
- `fork()` creates a child process (exact copy of parent)
- `execvp()` replaces the child's memory image with a new program
- `waitpid()` reaps child exit status, preventing zombie processes

### I/O Redirection: `dup2()`
- `dup2(fd, STDOUT_FILENO)` redirects stdout to a file
- File descriptors are properly closed after duplication to prevent leaks

### Piping: `pipe()` + `dup2()`
- `pipe()` creates a unidirectional data channel `[read_end, write_end]`
- Connected across processes: `cmd1 stdout → pipe → cmd2 stdin`
- **All pipe fds closed in both parent and children** to ensure EOF signaling

### Signal Handling: `sigaction()`
- Preferred over `signal()` for defined POSIX behavior
- `SA_RESTART` flag prevents interrupted syscall errors
- Only async-signal-safe functions used in handlers (`write()`, not `printf()`)

### /proc Filesystem: Kernel Interface
- `/proc/[pid]/stat` — CPU time, memory, process state
- `/proc/meminfo` — Total system memory
- `/proc/uptime` — System uptime for CPU% calculation

### Memory Management
- Stack-allocated buffers in the REPL loop (zero heap allocation per iteration)
- Parser points into the input buffer (no `strdup()` for arguments)
- Only `strdup()` for job table entries → explicitly `free()`'d on cleanup
- AddressSanitizer in debug builds catches any leaks

---

## Built-in Commands

```
cd [dir]       Change directory (default: $HOME, supports: -, ~)
exit [code]    Exit the shell with optional exit code
help           Display available commands and usage
jobs           List background and stopped jobs
fg [%id]       Resume a job in the foreground
bg [%id]       Resume a stopped job in the background
ash_top        Real-time process monitor (reads /proc)
```

---

## Usage Examples

```bash
# Basic commands
ls -la
pwd

# I/O Redirection
echo "Hello ASH" > output.txt
cat < input.txt > output.txt
gcc main.c 2> errors.log

# Piping
ls -la | grep ".c" | wc -l
cat /proc/cpuinfo | head -20

# Background execution
sleep 100 &
jobs
fg %1

# Process monitor
ash_top
```

---

*ASH Shell — Built with ❤ at NIT Srinagar*
