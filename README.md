# UsageWidget Local

[English](README.en.md) · 基于 [KaN9M1/UsageWidget 的 c424201](https://github.com/KaN9M1/UsageWidget/tree/c424201736b7a9d03751cfcf87011fe90fc6934b) 修改的 Windows 10/11 桌面额度浮窗。保留原作者的中英文、精简模式、深浅主题、置顶和背景图设置。

![原项目的界面示例，数值仅供演示](assets/preview-dark.png)

## 在 Windows 上构建

1. 切换到 `feat/local-usage` 分支。核对本页标题，原仓库的安装包不含本分支改动。
2. 安装 Visual Studio 2019 或 2022 的「使用 C++ 的桌面开发」工作负载和 Windows SDK。在项目目录运行 `build.bat`。
3. 确认已安装并登录官方 Codex CLI。在当前用户可写的目录运行 `UsageWidgetLocal.exe`。首次启动仅启用 Codex，启动即查询，默认每 5 分钟刷新。右键管理数据源和刷新间隔，双击立即刷新。

配置使用程序同目录的 `UsageWidgetLocal.ini`，不读取旧版配置。请只使用可信来源的 CLI，并检查 Windows PATH 中同名程序的位置。

## 数据如何流动

| 服务 | 来源与限制 |
| --- | --- |
| Codex | 启动本机 `codex app-server --listen stdio://`，通过 [App Server](https://developers.openai.com/codex/app-server/) 请求 `account/rateLimits/read`。由官方客户端处理登录和联网。只显示能确定时长和未来重置时间的窗口。 |
| Claude | 仅读取下文的本地缓存，不直接向 Claude 发请求。每 30 秒左右检查缓存，超过一小时的快照或已重置的窗口会被隐藏。 |
| Antigravity | [官方 CLI](https://antigravity.google/docs/cli/commands/usage/) 的 `agy usage --json`。 |
| Meta Muse | [官方 CLI](https://dev.meta.ai/docs/muse-code/changelog) 的 `muse usage --json`。字段随版本变化，显示效果取决于本机 CLI 返回的数据。 |
| DeepSeek | 按需设置用户环境变量 `DEEPSEEK_API_KEY`，重启浮窗后启用。直接调用[余额 API](https://api-docs.deepseek.com/api/get-user-balance)，禁止 HTTP 重定向。 |

浮窗不再读取 Codex 或 Claude 的订阅凭据文件，不扫描会话日志，不保存 CLI 原始输出，也不再执行来自 INI 的自定义命令。外部 CLI 仍可访问它们自己的登录信息和网络，并继承系统环境变量。只启用你需要的服务。使用前请自行核对服务条款。

## 可选的 Claude Code 状态栏

将程序放在固定位置。参照 [Claude Code 状态栏文档](https://code.claude.com/docs/en/statusline)，将下面的字段合并到用户的 `~/.claude/settings.json`。按实际情况修改示例路径。若已有状态栏命令，请先备份，避免覆盖。

```json
{
  "statusLine": {
    "type": "command",
    "command": "C:/Tools/UsageWidgetLocal.exe --claude-statusline"
  }
}
```

启动 Claude Code，等首次响应后在浮窗右键开启 Claude。状态栏进程从标准输入读取 JSON，只将两个额度窗口的已用百分比、重置时刻和采集时间写入 `%LOCALAPPDATA%\\UsageWidgetLocal\\claude.json`。不含会话、路径或账号标识。状态栏同时在终端输出剩余百分比。单个 Windows 用户只有一份缓存，切换账号时请先清除缓存。停用时移除该命令并删除缓存。

## 验证与许可

在安装 Python 3.9+ 及 g++ 或 MSVC 的环境运行 `python check.py`。该脚本使用模拟输入编译并测试实际解析逻辑，不需要账号。Windows 界面及真实客户端互操作还需实机验证。

Copyright (c) 2026 KaN9M1。原项目和本分支遵循 [MIT + NO CLAUDE License (MITNC-1.0)](LICENSE)，包含第 2 节的限制。请保留完整许可。
