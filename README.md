# Termux-bash-log
Termux's log software for Bash

# cmdlog

Records every shell command with human-readable actions, working directory,
user, host, and exit status. Designed for Termux and Linux.

## Install (Termux)

    pkg install clang make
    ./install.sh

The installer detects and disables any previous cmdlog installation,
then builds and installs the new one.

## Config

Default config: `~/.config/cmdlog/config`

    # log file (default ~/shell.log)
    log_file=~/shell.log
    # state file (default ~/.shell.log.state)
    state_file=~/.shell.log.state
    # format: text | json
    format=text
    # re-exec behaviour for exit 127:
    #   off | simple | whitelist
    reexec=simple
    # rotate when log exceeds size (0 = never)
    max_size=0
    rotate_keep=3
    # extra fields
    record_pwd=1
    record_user=1
    record_host=1
    record_pid=1
    # comma-separated lists
    ignore=cd,clear,history
    whitelist=ls,cat,pwd,which,type,id,uname

Environment variables override config:

| Variable | Meaning |
|----------|---------|
| `SHELL_LOG_FILE` | log path |
| `SHELL_LOG_STATE` | state path |
| `SHELL_LOG_CONFIG` | config path |
| `SHELL_LOG_FORMAT` | `text` \| `json` |
| `SHELL_LOG_REEXEC` | `off` \| `simple` \| `whitelist` |
| `SHELL_LOG_MAX_SIZE` | e.g. `10M`, `0` disables |

## Example log lines

Text:

    CMD: ls -la | ACTION: displayed directory contents | PWD: /home/u | USER: u | HOST: termux | PID: 12345 | TIME: 2024-01-01 12:34:56

JSON:

    {"cmd":"ls -la","exit":0,"action":"displayed directory contents","pwd":"/home/u","user":"u","host":"termux","pid":12345,"time":"2024-01-01 12:34:56"}

## Notes

- `reexec=simple` re-runs unknown commands to capture their error output. If
  you worry about side effects of re-execution, switch to `whitelist` mode.
- `PROMPT_COMMAND` overwrites `$?` for the *next* prompt. This is a bash
  limitation; cmdlog itself always exits 0 so it does not make it worse.
