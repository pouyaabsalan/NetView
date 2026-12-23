# NetView

[**English**](README.md) | [**فارسی**](README.fa.md) | [**العربية**](README.ar.md) | [**Русский**](README.ru.md) | **中文** | [**हिन्दी**](README.hi.md) | [**Changelog**](CHANGELOG.md)

[![Platform](https://img.shields.io/badge/Platform-Windows%20%7C%20Linux%20%7C%20macOS-0078D6?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)
[![Size](https://img.shields.io/badge/Portable%20Size-~1.58%20MB-38BDF8?style=flat-square)](https://github.com/pouyaabsalan/NetView/releases)
[![Telegram](https://img.shields.io/badge/Telegram-@pouyaabsalandev-26A5E4?style=flat-square)](https://t.me/pouyaabsalandev)

**NetView** 是一款轻量级跨平台原生网络监控与带宽管理工具，支持 **Windows 10/11、Linux 与 macOS (Universal)**，旨在实时监测上传下载速度、识别消耗流量的程序与系统服务、管理关注列表、控制单应用限速或拦截联网、监控多节点 Ping 延迟，并有效防止流量超额。

**开发者：** **PouyaDev** (Pouya Absalan)  
**Telegram 频道：** [t.me/pouyaabsalandev](https://t.me/pouyaabsalandev)

---

## 核心功能

- **实时网速与累计流量统计**：实时显示下载/上传速率、60 秒动态折线图，以及 **本次会话 / 今日 / 本月 / 安装以来** 流量统计并支持一键确认清零。
- **稳定排序的应用流量识别**：精准统计应用程序与 Windows 后台服务流量，支持用户自选稳定的 **从高到低** 或 **从低到高** 排序，列表不再每秒跳动。
- **关注列表与多功能悬浮窗**：将常用程序标记为关注（`★`），桌面悬浮小组件支持在 **全部 / 关注 / Ping 列表** 三种模式间切换。
- **单应用限速与一键拦截**：为任意程序设置独立的下载/上传限速（KB/s）或一键断网拦截，支持直接选择 `.exe` 文件与 **热点省流模式**。
- **多 IP Ping 监控与任务栏轮播**：支持添加任意数量的 IP 或域名，并在时钟旁的任务栏监控条中开启 **数字编号轮播（Slider）**（如 `1: 42ms`、`2: 165ms`）。
- **隐私保护、6 种语言与自动更新**：支持切换顶部显示的 **内网 IP / 公网 IP** 与一键隐藏 IP，采用 5 大折叠分类设置页面，支持 **中文、英文、波斯语、阿拉伯语、俄语、印地语**，支持 CSV/JSON 导出与 GitHub 自动更新并保留历史数据。

---

## V 0.0.6 更新日志

- **新增 Linux 与 macOS 原生版本**：正式发布 **Linux**（`.deb` 与 `.tar.gz`）和 **macOS Universal（`arm64 + x86_64` `.dmg` 与 `.zip`）** 版本。

- **任务栏 Ping 轮播模式**：在时钟旁的任务栏显示中新增轮播滑块模式，按编号依次展示全部配置的 Ping 目标。
- **内网 IP / 公网 IP 显示切换**：可在设置中选择主界面顶部显示本地局域网 IP（LAN）或公网 IP（WAN）。
- **桌面悬浮窗显示 Ping 列表**：悬浮小组件新增编号 Ping 列表视图，随时掌握所有目标延迟状态。
- **新增 4 种语言与分类设置**：移除顶部语言按钮并统一移至设置页面，新增 **简体中文、阿拉伯语、俄语、印地语** 支持，并将设置整理为 5 个可折叠分类面板。
- **稳定的应用用量排序**：列表按累计流量稳定排序，支持用户自由切换 **从高到低** 或 **从低到高**。

---

© 2026 **PouyaDev** (Pouya Absalan).
