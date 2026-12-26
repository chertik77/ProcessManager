<div align="center">

# Processik

A process manager for the terminal, written in C — see what is running on
your machine and how much CPU and memory each process uses, on macOS and Linux.

[![C](https://img.shields.io/badge/C17-A8B9CC?logo=c&style=flat&colorA=000000&colorB=000000)](https://en.cppreference.com/w/c/17)
[![macOS](https://img.shields.io/badge/macOS-000000?logo=apple&style=flat&colorA=000000&colorB=000000)](https://www.apple.com/macos)
[![Linux](https://img.shields.io/badge/Linux-FCC624?logo=linux&style=flat&colorA=000000&colorB=000000)](https://kernel.org)

</div>

```
  ◆ processik  8 cores                                                        ⠸ live

  ╭─ CPU ───────────────────╮ ╭─ Memory ────────────────╮ ╭─ Processes ─────────────╮
  │ 23.7%               ▂▃▃ │ │ 6.2G                    │ │ 510                     │
  │ all cores               │ │ of 8.0G · 78% used      │ │ sorted by CPU           │
  │ █████▍                  │ │ ██████████████████▋     │ │  4 running   1 stopped  │
  ╰─────────────────────────╯ ╰─────────────────────────╯ ╰─────────────────────────╯

  ╭─────────────────────────────────────────────────────────────────────────────────╮
  │     PID  Name                      Status       CPU ↓                    Memory │
  │─────────────────────────────────────────────────────────────────────────────────│
  │▎   1490  Safari                    ● running    ██▌         24.8%        295.2M │
  │    1262  Terminal                  ● sleeping   ▋            6.6%         65.3M │
  │    1088  Finder                    ● sleeping   ▏            1.2%         34.3M │
  │     912  zsh                       ● sleeping                0.4%          2.6M │
  ╰─────────────────────────────────────────────────────────────────────────────────╯
   ↵  details    /  search    s  sort    p  pause    x/X  end    q  quit     1 / 510
```

## Features

- **Interactive View:**
  A live dashboard in the terminal, styled after shadcn/ui's zinc theme:
  system CPU with a usage history sparkline, memory in use, process counts and
  a scrollable process table that refreshes every 1.5 seconds and keeps your
  selection on the same process. Falls back to 256 colours when the terminal
  has no true colour.

- **Process Listing:**
  Every running process with its PID and name, read straight from the
  operating system — `libproc` on macOS and the `/proc` filesystem on Linux.

- **Usage History and Details:**
  Every process keeps its last 90 seconds of CPU and memory samples in a ring
  buffer carried across refreshes. Press `Enter` for a live panel with charts,
  average, low and peak values, plus the owner, thread count and full command
  line.

- **Search:**
  Press `/` and type to filter the table by name, ignoring case, or by PID.
  The filter stays while the list refreshes, and hidden processes keep
  recording their history.

- **Process Control:**
  Pause and resume the selected process, or end it with `SIGTERM` or
  `SIGKILL` after a confirmation. PID 0, PID 1 and processik itself are
  protected, and errors such as missing permissions are shown in the header.

- **CPU Usage:**
  Measured the way htop does it: two samples of each process's CPU time one
  second apart, divided by the time that passed. Reported per core, so a
  process busy on two cores shows 200%.

- **Memory Usage:**
  Resident memory — the RAM a process actually occupies — shown in
  human-readable units such as `4.0K`, `65.3M` or `1.5G`.

- **Sorting:**
  Order the list by CPU (the default, busiest first), memory, PID or name.
  Processes whose usage the system won't report always sort last, and ties
  are broken by PID so the order is stable.

- **Cross-Platform Core:**
  Everything OS-specific lives behind a small platform interface, so the
  process model, CPU math and output are shared between macOS and Linux and
  only one file per system talks to the kernel.

- **Built to Be Safe:**
  Compiled as strict C17 with an extensive warning set treated as errors,
  linted with clang-tidy, and run under AddressSanitizer and
  UndefinedBehaviorSanitizer in CI on every change.

## Getting Started

You need macOS or Linux, a C17 compiler (clang or gcc) and `make`.

```sh
git clone https://github.com/chertik77/Processik.git
cd Processik
make
./build/processik
```

To install it on your `PATH`:

```sh
sudo make install               # into /usr/local/bin
make install PREFIX=~/.local    # or into ~/.local/bin, no sudo
```

Remove it again with `make uninstall` (using the same `PREFIX`).

## Usage

```
Usage: processik [options]

Show running processes with their CPU and memory usage.
Opens an interactive view in a terminal, or prints a table when
the output is piped.

Options:
  -s, --sort KEY  Sort by cpu (default), memory, pid or name
  -o, --once      Print one snapshot as a table and exit
  -h, --help      Show this help and exit
  -V, --version   Show the version and exit
```

```sh
processik                 # interactive view, busiest processes first
processik --sort memory   # start sorted by memory
processik --once -s name  # print one alphabetical snapshot
processik | head          # piped output is always a snapshot
```

| Key                     | Action                                   |
| ----------------------- | ---------------------------------------- |
| `↑` `↓` or `j` `k`      | Move the selection                       |
| `PgUp` `PgDn`           | Move by a page                           |
| `Home` `End` or `g` `G` | Jump to the first or last process        |
| `Enter`                 | Show the selected process's details      |
| `/`                     | Search by name or PID                    |
| `s`                     | Cycle the sort: CPU, memory, PID, name   |
| `p`                     | Pause or resume the selected process     |
| `x`                     | Terminate the selected process           |
| `X`                     | Force kill the selected process          |
| `q` or `Esc`            | Quit, or close a panel, dialog or search |

On macOS the kernel only reports CPU and memory for your own processes, so
other users' processes show `—` (or `-` in a snapshot). Run `sudo processik` to see everything. Linux
shows every process without extra permissions.

## Development

| Command        | Description                                              |
| -------------- | -------------------------------------------------------- |
| `make`         | Optimised build in `build/`                              |
| `make run`     | Build and run                                            |
| `make debug`   | Build with AddressSanitizer and UBSan in `build/debug/`  |
| `make format`  | Format the code with clang-format                        |
| `make lint`    | Lint the code with clang-tidy                            |
| `make check`   | Lint, build and verify formatting — what CI runs         |
| `make clean`   | Remove `build/`                                          |

Formatting and linting use clang-format and clang-tidy 23
(`brew install clang-format llvm` on macOS).

```
src/
├── main.c           entry point: interactive view or snapshot
├── cli.c            command-line options
├── process.c        process model and CPU usage
├── system.c         system-wide CPU usage
├── sort.c           sorting by CPU, memory, PID or name
├── control.c        pausing, resuming and ending processes with signals
├── search.c         matching processes by name or PID
├── history.c        ring buffer of recent CPU and memory samples
├── command.c        joining a process's arguments into one line
├── user.c           user names from user IDs
├── table.c          snapshot table output
├── format.c         human-readable sizes
├── clock.c          monotonic time and sleeping
├── platform/
│   ├── platform.h   interface each operating system implements
│   ├── darwin.c     macOS, via libproc and Mach
│   └── linux.c      Linux, via /proc
└── ui/
    ├── app.c        event loop, sampling and key handling
    ├── view.c       screen layout: header, cards, table, footer
    ├── draw.c       widgets: cards, progress bars, sparklines, badges
    ├── theme.h      colour palette
    └── termbox.c    builds the vendored termbox2 library
vendor/
└── termbox2/        terminal library (MIT), github.com/termbox/termbox2
```

## Languages and Tools

![Languages and Tools](https://skills.syvixor.com/api/icons?i=c,apple,linux,llvm,bash,githubactions,vscode&perline=7)

## License

Released under the [MIT License](./LICENSE) — © 2026 Denys Babych.
