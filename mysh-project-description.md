# mysh — A Miniature Unix Shell in C

**A self-study project for learning C through core operating-systems concepts**
Version 1.0 · July 2026

---

## 1. Overview

`mysh` is a command-line shell: a program that prints a prompt, reads a command, executes it, and loops. It is the program you are already using every time you open a terminal — `bash` and `zsh` are just very grown-up versions of what you will build.

By the end of this project, you will be able to type this into *your own program* and have it work:

```
mysh> cat notes.txt | grep TODO > found.txt &
```

That one line exercises process creation, program execution, file descriptors, inter-process communication, and background job handling — which is to say, a large slice of the process-management portion of an operating systems course, implemented with your own hands.

The project is deliberately incremental. A working version 1 is about 60 lines of C. Every milestone after that adds one OS concept and one chunk of C skill, and the shell keeps working the whole way through.

**Scope honesty:** this project covers processes, system calls, file descriptors, pipes, and signals extremely well. It does *not* cover scheduling internals, memory management, or file-system implementation — revise those separately.

## 2. Why a shell? (mapping to your OS course)

| OS course topic | Where it shows up in mysh |
|---|---|
| Process creation & lifecycle | `fork()`, parent/child, PIDs (M3) |
| The exec family & program loading | `execvp()` replacing the process image (M3) |
| Waiting, exit status, zombies, orphans | `waitpid()`, reaping background jobs (M3, M7) |
| System calls vs. library calls | `man 2` vs. `man 3` everywhere |
| File descriptors & the open-file table | `open()`, `dup2()`, redirection (M5) |
| Inter-process communication | `pipe()` and pipelines (M6) |
| Signals | `SIGINT`, `SIGCHLD`, handlers (M7) |
| Why some commands can't be programs | built-ins like `cd` (M4) |

## 3. Learning objectives

**C language skills** you will be forced to actually use, not just read about:

- Strings as `char` arrays: buffers, null terminators, `fgets`, stripping newlines, and why C strings are the way they are.
- Pointers and arrays of pointers: building a `char *argv[]` by hand and understanding exactly what `execvp` receives.
- The compile–warn–debug loop: `gcc -Wall -Wextra`, `gdb`, and `valgrind` as everyday tools rather than emergency measures.
- Error handling C-style: checking return values of every system call and using `errno`/`perror` to find out what went wrong.

**OS understanding** you will be able to explain on paper afterwards:

- What `fork()` really does (one call, two returns) and how parent and child differ.
- Why `exec` doesn't return on success, and what a process image actually is.
- Where zombie processes come from and how `wait` prevents them.
- How file descriptors 0/1/2 work and how redirection and pipes are *just* fd manipulation before `exec`.
- How Ctrl-C actually reaches a process, and why the shell survives it while your command dies.

## 4. Environment & setup

You need a Linux environment. On Windows, WSL2 with Ubuntu is the easiest route and fully sufficient; a native Linux install or VM works equally well.

Install the toolchain:

```bash
sudo apt update
sudo apt install build-essential gdb valgrind manpages-dev
```

Verify it works:

```bash
gcc --version        # should print gcc 11+ or similar
man 2 fork           # should open the fork() system-call manual
```

Standard compile command for this project:

```bash
gcc -std=c11 -Wall -Wextra -g -o mysh mysh.c
```

Treat every warning as a bug. When something crashes mysteriously, recompile with `-fsanitize=address` and the crash will usually explain itself.

A note on manuals: section 2 (`man 2 fork`) is system calls, section 3 (`man 3 strtok`) is C library functions. The man pages are the primary documentation for this entire project — get comfortable in them before reaching for Google.

## 5. Architecture at a glance

The whole program is one loop:

```
            ┌──────────────────────────────┐
            │    print prompt "mysh> "     │◄─────────────┐
            └──────────────┬───────────────┘              │
                    read line (fgets)                     │
                           │                              │
                  tokenize → argv[] (NULL-terminated)     │
                           │                              │
              built-in? ──yes──► run inside the shell ────┤
                           │ no                           │
                        fork()                            │
                     ┌─────┴──────┐                       │
                  child          parent                   │
             execvp(argv)     waitpid(child) ─────────────┘
```

Everything in milestones 5–7 (redirection, pipes, background) is a variation on what the child does between `fork()` and `execvp()`.

## 6. Milestones

Each milestone lists its goal, requirements, acceptance tests (run them literally in your terminal), hints (function names only — the man pages are the API docs), and checkpoint questions. The checkpoint questions are exam-style: if you can answer them aloud without notes, you have understood the milestone.

---

### M0 — Toolchain check *(one evening)*

**Goal:** a compiling, running C program and a minimal Makefile.

**Requirements:** "hello world" builds with the flags from §4; a `Makefile` with a `mysh` target and a `clean` target.

**Pitfall to know now:** Makefile recipe lines must start with a **tab**, not spaces. This has ruined more first Makefiles than any other error.

---

### M1 — The REPL *(1–2 evenings)*

**Goal:** an infinite prompt loop with clean exits.

**Requirements:**

- Print `mysh> ` and read one line with `fgets` into a fixed buffer (`#define MAX_LINE 1024`).
- Strip the trailing newline; for now, echo the line back (`you typed: ls -l`) so there is observable behavior.
- Empty input just reprompts.
- Typing `exit` quits; pressing Ctrl-D (end of input) also quits cleanly with a final newline.

**Acceptance test:**

```
$ ./mysh
mysh> hello world
you typed: hello world
mysh>
mysh> exit
$
```

**Hints:** `fgets`, `strcspn` (elegant newline strip), `strcmp`, `fflush(stdout)` if the prompt doesn't appear.

**Checkpoint:** what does `fgets` return at end-of-file, and why is checking that return value the correct way to detect Ctrl-D?

---

### M2 — The tokenizer *(1–2 evenings)*

**Goal:** turn `"  ls   -l  /tmp "` into `{"ls", "-l", "/tmp", NULL}`.

**Requirements:**

- Split the line on spaces and tabs into `char *argv[MAX_ARGS]` (`#define MAX_ARGS 64`).
- The array **must** end with a `NULL` pointer — `execvp` depends on it.
- Leading, trailing, and repeated whitespace must all be handled.
- Temporarily print the tokens one per line to verify (delete this in M3).

**Acceptance test:**

```
mysh>    ls    -l   /tmp
[0] ls
[1] -l
[2] /tmp
```

**Hints:** `strtok` or (better habit) `strtok_r`. Understand that it *modifies your buffer in place* — that is the pointer lesson of this milestone.

**Checkpoint:** after tokenizing, do your `argv` pointers point into freshly allocated memory or into the original line buffer? Why does that matter for the buffer's lifetime?

---

### M3 — Running programs *(the heart — 2–3 evenings)*

**Goal:** actually execute commands.

**Requirements:**

- `fork()` a child; the child calls `execvp(argv[0], argv)`; the parent calls `waitpid` and only then reprompts.
- If `execvp` fails, the child prints an error (`perror`) and **must** call `_exit(127)` immediately.
- Unknown commands must never kill the shell.

**Acceptance test:**

```
mysh> ls -l
total 16
-rwxr-xr-x 1 rezi rezi 16744 Jul  2 20:14 mysh
mysh> sleep 2          ← prompt returns only after ~2 seconds
mysh> qwertyuiop
mysh: qwertyuiop: No such file or directory
mysh> ls               ← still alive
```

**Hints:** `fork`, `execvp`, `waitpid`, `_exit`, `perror`.

**Checkpoints:**

- `fork()` is called once but returns twice. What does it return in the parent, and what in the child?
- What happens if the child forgets to `_exit` after a failed `exec`? Try it and watch two shells fight over your keyboard.
- What is a zombie process, and at what exact moment in your code does one exist?

---

### M4 — Built-in commands *(1 evening)*

**Goal:** `exit`, `cd`, `pwd` — commands that run inside the shell process itself.

**Requirements:**

- Before forking, check `argv[0]` against the built-in list.
- `cd <dir>` changes directory (`chdir`); `cd` with no argument goes to `$HOME` (`getenv`). Errors (`cd /nonexistent`) print a message and don't crash.
- `pwd` prints the current directory (`getcwd`).
- `exit` optionally takes a status: `exit 2`.

**Acceptance test:**

```
mysh> cd /tmp
mysh> pwd
/tmp
mysh> cd /nope
mysh: cd: /nope: No such file or directory
```

**Checkpoint (conceptual gold):** why *can't* `cd` be an ordinary external program? Write a tiny standalone `cd.c` that calls `chdir` and run it from your shell — explain what you observe in terms of process address spaces and per-process state.

---

### M5 — I/O redirection *(2 evenings)*

**Goal:** `cmd > file`, `cmd >> file`, `cmd < file`.

**Requirements:**

- Detect `>`, `>>`, `<` tokens; remove them and the filename from `argv` before exec.
- In the **child**, after `fork` and before `exec`: `open()` the file with the right flags (`O_WRONLY | O_CREAT | O_TRUNC` for `>`, `O_APPEND` instead of `O_TRUNC` for `>>`, `O_RDONLY` for `<`), then `dup2()` it onto fd 1 or fd 0, then `close()` the original fd.
- Create files with mode `0644`.

**Acceptance test:**

```
mysh> ls > files.txt
mysh> wc -l < files.txt
4
mysh> echo hi >> files.txt
mysh> echo hi >> files.txt      ← files.txt now ends with two "hi" lines
```

**Hints:** `open`, `dup2`, `close`; read `man 2 dup2` twice.

**Checkpoints:** why must the redirection happen in the child rather than the parent? Why does it survive `exec` at all? (Look up what `exec` does and does not reset.)

---

### M6 — Pipes *(2–3 evenings)*

**Goal:** `cmd1 | cmd2`, then arbitrary-length pipelines.

**Requirements:**

- Stage 1: exactly one `|`. Create a `pipe()`, fork two children, `dup2` the write end onto child 1's stdout and the read end onto child 2's stdin, close **all** pipe fds in **every** process, wait for both.
- Stage 2: generalize to `cmd1 | cmd2 | ... | cmdN` with a loop.

**Acceptance test:**

```
mysh> ls | wc -l
4
mysh> cat mysh.c | grep fork | wc -l
3
```

**Hints:** `pipe`, `dup2`, `close`, one `waitpid` per child.

**Checkpoint (the classic):** if the parent forgets to close the write end of the pipe, `grep` hangs forever even after `cat` finishes. Explain exactly why, in terms of when a reader sees end-of-file on a pipe. This is a beloved exam question.

---

### M7 — Signals & background jobs *(2–3 evenings)*

**Goal:** `cmd &` and a shell that survives Ctrl-C.

**Requirements:**

- A trailing `&` runs the command without waiting; print the child's PID like `[12345]` and reprompt immediately.
- Background children must not accumulate as zombies. Two valid strategies: a `SIGCHLD` handler that loops `waitpid(-1, NULL, WNOHANG)`, or "lazy reaping" — the same loop run before printing each prompt.
- Ctrl-C must kill the foreground command but never the shell. Simplest correct approach: the shell sets `SIGINT` to `SIG_IGN`; each child resets it to `SIG_DFL` before `exec`.

**Acceptance test:**

```
mysh> sleep 30 &
[12345]
mysh> ps                    ← sleep is running; prompt came back instantly
mysh> sleep 100
^C
mysh>                       ← shell alive, sleep 100 is gone
```

*(After the background sleep finishes, `ps` must show no `<defunct>` entries.)*

**Hints:** `sigaction` (preferred over `signal`), `WNOHANG`, `SIG_IGN`, `SIG_DFL`.

**Checkpoints:** where exactly do zombies come from, and which `waitpid` arguments prevent them without blocking the shell? Why does the child need to *reset* the SIGINT disposition — what do children inherit across `fork` and keep across `exec`?

---

### M8 — Stretch goals *(optional, in any order)*

- **Exit status:** remember the last command's status and support `echo $?`-style querying (or print it when non-zero).
- **Quoting:** make `echo "hello   world"` a single argument — this upgrades your tokenizer into a small state machine.
- **Variables:** expand `$HOME` and friends via `getenv`.
- **Sequencing:** support `cmd1 ; cmd2`.
- **History & line editing:** link against GNU readline (`-lreadline`) for arrow keys — note this is your first external library and changes the build.

## 7. Requirements summary

| ID | Requirement | Milestone |
|---|---|---|
| R1 | Prompt–read–execute loop; empty input reprompts | M1 |
| R2 | `exit` and Ctrl-D terminate cleanly | M1 |
| R3 | Whitespace tokenization into NULL-terminated `argv` | M2 |
| R4 | External commands via `fork` + `execvp`; parent waits | M3 |
| R5 | Unknown commands error out; shell survives any input | M3 |
| R6 | Built-ins `cd` (defaulting to `$HOME`), `pwd`, `exit [n]` | M4 |
| R7 | Redirections `>`, `>>`, `<` | M5 |
| R8 | Pipelines: single `\|`, then arbitrary length | M6 |
| R9 | `&` backgrounds a command and prints its PID | M7 |
| R10 | No zombie accumulation; Ctrl-C never kills the shell | M7 |
| R11 | Clean compile with `-Wall -Wextra`; valgrind-clean session | all |

## 8. Constraints & rules of the game

- **Language:** C11, POSIX APIs only. **`system()` and `popen()` are banned** — they *are* a shell, so using them defeats the entire purpose.
- **Limits:** fixed buffers are fine and encouraged for v1 (`MAX_LINE 1024`, `MAX_ARGS 64`, `MAX_PIPES 16`). Document them; reject longer input gracefully instead of overflowing.
- **Robustness:** no input may crash the shell — not empty lines, not 5000 characters of garbage, not a lone `|`.
- **Honest learning:** write every line yourself; use tutorials only to compare *after* your own attempt. The struggle with the man page is where the learning happens.

## 9. Suggested code layout

Stay in a single `mysh.c` through M3. From M4 on, split:

```
mysh/
├── Makefile
├── mysh.h        shared constants, structs, prototypes
├── main.c        the REPL loop
├── parser.c      tokenizing, detecting < > >> | &
├── exec.c        fork/exec/wait, redirection, pipes
└── builtins.c    cd, pwd, exit
```

Matching Makefile:

```make
CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -g
OBJS    = main.o parser.o exec.o builtins.o

mysh: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS)

%.o: %.c mysh.h
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f mysh $(OBJS)
```

## 10. System-call cheat sheet

| Function | Header | Purpose | Manual |
|---|---|---|---|
| `fork` | `unistd.h` | create a child process (returns twice) | `man 2 fork` |
| `execvp` | `unistd.h` | replace process image; searches `$PATH` | `man 3 exec` |
| `waitpid` | `sys/wait.h` | wait for / reap a child; `WNOHANG` polls | `man 2 waitpid` |
| `_exit` | `unistd.h` | terminate child immediately after failed exec | `man 2 _exit` |
| `chdir`, `getcwd` | `unistd.h` | change / read working directory | `man 2 chdir` |
| `open`, `close` | `fcntl.h` | files → file descriptors (redirection) | `man 2 open` |
| `dup2` | `unistd.h` | clone an fd onto stdin/stdout | `man 2 dup2` |
| `pipe` | `unistd.h` | connected fd pair for IPC | `man 2 pipe` |
| `sigaction` | `signal.h` | install signal handlers | `man 2 sigaction` |
| `perror`, `errno` | `stdio.h`, `errno.h` | report why a call failed | `man 3 perror` |
| `fgets` | `stdio.h` | read a line safely into a buffer | `man 3 fgets` |
| `strtok_r`, `strcmp` | `string.h` | tokenize / compare strings | `man 3 strtok` |
| `getenv` | `stdlib.h` | read `$HOME`, `$PATH` | `man 3 getenv` |

## 11. The classic pitfalls

1. **Missing NULL terminator on `argv`** — `execvp` reads until NULL; forgetting it is undefined behavior that "works sometimes," which is worse than never.
2. **Not exiting after failed `exec`** — the child falls through into the REPL and you have two shells reading one keyboard.
3. **The `fgets` newline** — your command becomes `"ls\n"` and nothing is found. Strip it once, early.
4. **`strtok` mutates the buffer** — your original line is destroyed after tokenizing; don't plan to reuse it.
5. **Forgotten `wait`** — every `fork` needs a reap eventually; watch `ps` fill with `<defunct>` entries if you skip it.
6. **Unclosed pipe fds** — a single forgotten write end anywhere means the reader never sees EOF and the pipeline hangs. Close ruthlessly, in every process.
7. **Invisible prompt** — `printf` without `\n` is buffered; `fflush(stdout)` after printing the prompt.
8. **Buffer off-by-ones** — always pass `sizeof(buf)` to `fgets`; prefer `snprintf` over `sprintf` on principle.
9. **Losing track of who runs what** — comment your code with `/* parent */` and `/* child */`; in gdb use `set follow-fork-mode child` to debug the child side.

## 12. Testing & debugging routine

After every milestone, re-run *all previous* acceptance tests — regressions in shells are sneaky. Before calling a milestone done:

```bash
valgrind --leak-check=full ./mysh     # run a full session, then exit
```

Zero leaks, zero invalid reads/writes. For crashes: `gdb ./mysh`, reproduce, `bt` for the backtrace. For zombie-hunting: run a background job, then `ps aux | grep defunct` in another terminal.

Edge cases to throw at every version: empty line, line of only spaces, Ctrl-D at the prompt, a 2000-character line, `|` with nothing around it, `cd` into a directory that doesn't exist, redirecting into a directory you can't write to.

## 13. Suggested schedule (aimed at an August exam)

| Week | Dates | Target | You have… |
|---|---|---|---|
| 1 | Jul 6 – 12 | M0–M3 | a shell that runs real commands |
| 2 | Jul 13 – 19 | M4–M5 | built-ins and redirection |
| 3 | Jul 20 – 26 | M6–M7 | pipelines, `&`, signal handling — feature-complete |
| 4 | Jul 27 – Aug 2 | buffer week | valgrind cleanup, stretch goals, README |

Budget roughly three or four sessions of 1–2 focused hours per week; adjust freely around your other exam prep. In August, the project becomes revision material: redo every checkpoint question from §6 on paper, without the code in front of you — they are precisely the kind of thing process-management exam questions are made of.

## 14. Definition of done

- All acceptance tests R1–R11 pass in one continuous shell session.
- One valgrind run exercising every feature reports no leaks and no errors.
- The project compiles with zero warnings under `-Wall -Wextra`.
- You can answer every checkpoint question in §6 out loud, without notes.
- *Optional but worth it:* push to GitHub with a short README and a demo GIF — "wrote a Unix shell in C (fork/exec, pipes, signals)" is a genuinely good line on a CV.

## 15. Resources

The man pages come first — they are the real documentation for everything here. Beyond them:

- **OSTEP — Operating Systems: Three Easy Pieces** (free online: https://pages.cs.wisc.edu/~remzi/OSTEP/) — the "Process API" chapters are a perfect companion to M3–M4 and excellent exam prep in their own right.
- **Stephen Brennan, "Tutorial – Write a Shell in C"** (https://brennan.io/2015/01/16/write-a-shell-in-c/) — covers roughly M1–M4; attempt each milestone yourself first, then compare.
- **Beej's Guide to Unix IPC** (https://beej.us/guide/bgipc/) — friendly deep dives on pipes and signals for M6–M7.
- **Modern C, Jens Gustedt** (free PDF from the author) — a current, rigorous C language reference when K&R feels dated.
