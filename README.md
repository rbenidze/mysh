# mysh

A minimal Unix shell written in C — built milestone by milestone as an
operating-systems learning project (fork/exec, file descriptors, pipes,
signals).

## Features

- Interactive prompt with `exit`
- Built-ins: `cd` (defaults to `$HOME`), `pwd`
- External commands via `fork` + `execvp`
- I/O redirection: `>`, `>>`, `<`
- Pipelines of arbitrary length: `cat file | grep x | wc -l`
- Background jobs with trailing `&`, reaped non-blockingly (`waitpid` + `WNOHANG`)
- Signal handling: the shell survives Ctrl-C; foreground children receive it

## Build

```
gcc -std=c11 -Wall -Wextra -g -o mysh mysh.c
```

## Example session

```
mysh > ls > files.txt
mysh > wc -l < files.txt
5
mysh > cat mysh.c | grep fork | wc -l
4
mysh > sleep 10 &
[4211]
mysh > pwd
/home/revaz/mysh
mysh > exit
```

## Known limitations (by design — learning project)

- Tokens must be whitespace-separated (`ls > out` works, `ls>out` does not)
- No quoting, escaping, globbing, or environment-variable expansion
- Redirection cannot be combined with pipelines (`a | b > f` unsupported)
- Built-ins cannot be redirected or piped
- Input lines are limited to 99 characters; at most 16 pipeline commands
