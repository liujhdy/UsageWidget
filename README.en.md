# UsageWidget Local

[中文](README.md) · A Windows 10/11 desktop quota widget based on [KaN9M1/UsageWidget at c424201](https://github.com/KaN9M1/UsageWidget/tree/c424201736b7a9d03751cfcf87011fe90fc6934b). The original compact view, themes, transparency and language controls are retained.

## Build and run

Check out `feat/local-usage`. Run `build.bat` with Visual Studio 2019 or 2022, Desktop development with C++ and a Windows SDK installed. Use the resulting `UsageWidgetLocal.exe` in a writable directory. Upstream release builds lack these changes.

Only Codex is enabled initially. The widget refreshes on launch and every five minutes by default. Double-click to refresh or right-click to select services, frequency and language. Settings live in a separate `UsageWidgetLocal.ini`.

## Sources

- Codex runs the installed [App Server](https://developers.openai.com/codex/app-server/) over stdio and calls `account/rateLimits/read`. Sign in through the official CLI first. The client handles its own authentication and network access. Only windows with a known duration and a future reset are shown.
- Claude uses a filtered [status line](https://code.claude.com/docs/en/statusline) snapshot. Merge the JSON below into `~/.claude/settings.json`, adjusting the path and backing up any existing status line. After the first Claude Code response, enable Claude in the widget.
- Antigravity and Meta Muse use `agy usage --json` and `muse usage --json`. Output formats may change between versions.
- DeepSeek uses its [balance endpoint](https://api-docs.deepseek.com/api/get-user-balance) with `DEEPSEEK_API_KEY` from the environment. Restart after configuring the variable.

```json
{
  "statusLine": {
    "type": "command",
    "command": "C:/Tools/UsageWidgetLocal.exe --claude-statusline"
  }
}
```

The status line stores numeric quota fields and collection time in `%LOCALAPPDATA%\\UsageWidgetLocal\\claude.json`. This file is shared by sessions of the same Windows user. Clear it when switching accounts. The widget polls it about every 30 seconds and discards expired windows and snapshots over one hour old. Remove the command and cache to uninstall the integration.

The widget no longer reads subscription credentials or conversation logs, saves raw CLI output or runs commands from INI files. Installed CLIs can use their own credentials, inherit environment variables and access the network. Check the executables on your PATH and review the applicable service terms.

## Testing and license

Run `python check.py` with Python 3.9+ and g++ or MSVC to compile and exercise the parser and RPC state machine using offline fixtures. The Windows UI and live integrations still require Windows validation.

Copyright (c) 2026 KaN9M1. This derivative retains the complete [MIT + NO CLAUDE License (MITNC-1.0)](LICENSE), including Section 2.
