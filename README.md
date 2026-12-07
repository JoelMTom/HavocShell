# HavocShell

HavocShell is a lightweight Linux shell written in C17 as a hands-on project for learning POSIX system programming. It implements command parsing, process creation, inter-process communication, file descriptor management, and basic signal handling without relying on an existing shell to execute commands.

## Features

- Execute external commands with `fork()` and `execvp()`.
- Multi-command pipelines (`|`) using `pipe()` and `dup2()`.
- Input (`<`), output (`>`), and append (`>>`) redirection.
- Background execution (`&`) with non-blocking child reaping using `waitpid()`.
- Built-in `cd` and `exit` commands.
- Interactive prompt displaying the last command's exit status.
- Basic SIGINT handling and child process cleanup.
- CMake Debug and Release configurations with compiler warnings and compilation database generation.

## Requirements

- Linux
- GCC or Clang with C17 support
- CMake 3.16 or later
- Git (to clone the repository)

On Arch Linux:

```sh
sudo pacman -S --needed base-devel cmake git
```

On Debian/Ubuntu:

```sh
sudo apt install build-essential cmake git
```

## Build

```sh
git clone https://github.com/JoelMTom/HavocShell.git
cd HavocShell
```

### Debug

```sh
cmake -S . -B build/Debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/Debug
```

### Release

```sh
cmake -S . -B build/Release -DCMAKE_BUILD_TYPE=Release
cmake --build build/Release
```

Debug builds use `-g -O0`, while Release builds use `-O3`. Both enable `-Wall -Wextra -Wpedantic`. With Makefiles or Ninja, `compile_commands.json` is generated in the build directory.

## Run

Launch directly:

```sh
./build/Debug/bin/Debug/HavocShell
```

Or use the custom CMake target from the repository root:

```sh
cmake --build build/Debug --target run
```

For Release, substitute `Release` for `Debug` in the commands above.

## Usage

The interactive prompt displays the status of the previous command:

```text
msh[0] ->
```

Enter the following examples inside HavocShell:

| Command | Description |
| --- | --- |
| `ls -la` | Execute an external command |
| `cd /tmp` | Change the working directory |
| `ls \| wc -l` | Connect two commands with a pipe |
| `echo hello > output.txt` | Redirect output to a file |
| `echo world >> output.txt` | Append output to a file |
| `wc -l < output.txt` | Read input from a file |
| `sleep 5 &` | Run a command in the background |
| `exit` | Exit the shell |

## Architecture

```text
Input -> Tokenizer -> Parser -> Built-in command or Pipeline executor
                                           |
                                           +-> fork / pipe / dup2 / execvp
                                           +-> waitpid / exit status
```

The tokenizer splits input into words and operators. The parser constructs commands and their pipeline, redirection, and background settings. The executor handles built-ins in the parent process, launches external commands in child processes, connects their file descriptors, and waits for foreground children or reaps background children on subsequent loop iterations.

## Project Structure

```text
HavocShell/
|-- CMakeLists.txt
|-- README.md
`-- src/
    `-- HavocShell.c
```

## Clean

```sh
cmake --build build/Debug --target clean
```

## Current Limitations

This is an educational shell rather than a complete Bash or POSIX shell replacement. Quoting, escaping, shell variable expansion, globbing, command substitution, command history, and full terminal job control (`jobs`, `fg`, `bg`) are not implemented. Redirection of built-in commands is not supported.
