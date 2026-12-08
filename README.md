# 4v4 算法足球：红队 Astra vs. 蓝队四席

一位 Astra 写红队四人的程序，另一位 Astra 带四位模型各写蓝队一人。这里收录 2026 年 12 月 7 日四个阶段版本实际使用的源码：蓝方带教、自主对照、15 分钟修补加赛，以及赛后独立补测。红方四个进程共用同一份终稿；蓝方每人用一个独立程序。

《Astra教练梦碎绿茵场》本期公开：[红队 Astra 魔王 V4 立绘与参考图](art/astra-red-v4/README.md) · [补测阵容的五份程序](#本期补测阵容)

## 先踢一场

在 Windows 10/11 上准备 Python 3.10+ 和 PATH 中的 MinGW-w64 `g++`（实测为 16.2.0），在仓库目录打开 PowerShell：

```powershell
python run.py build
python run.py replay coached
python run.py replay solo
python run.py replay repair
python run.py replay supplement
```

四条 `replay` 命令使用同一个历史种子 `760915500636320`：蓝队在左并先开球，红队用控球传切模式，每场 1,200 步。带教和自主版对应各自的第 **045** 场，比分是 **1:17、0:25**（蓝 : 红）；修补加赛与赛后补测对应各自的第 **023** 场，比分是 **1:14、0:13**。CPU 限时判定会影响复跑轨迹：例如，我们从源码复跑补测 023 时踢成了 **0:14**，正式补测成绩仍为 **0:13**。

每场的比分与席位状态在 `.build/<版本>/result.json`，原生逐步回放在同目录的 `replay.txt`。裁判需要 Windows 用户会话能创建 AppContainer，八个进程各自隔离；使用普通 PowerShell，不需要管理员。无需模型账号或录像软件。源码编译沿用赛时 C++17 静态链接选项，发布脚本直接调用本机编译器；[选手协议](referee/protocol.md)记录每步输入、输出及物理规则。

## 哪些稿件上了场

- **红队，四席共用：** [Astra 6.2 Max · Astra-bot](players/red/player.cpp) 独立写四人的共用程序。原生工具故障导致红席停工并重接，裁判给红方 10 分钟技术补时。这里发布的是补时终稿，四个版本都用它。
- **蓝队，四席各写一人：** 带教版由 Astra 6.2 Max 提供战术指导；自主版从共同初稿分出后由各席独立完成。参赛时 Step 5 走 WorkBuddy，DeepSeek V4.1 Flash 走 TRAE 标准型，两席按各平台免费额度参赛。

| 球衣 | 作者 | 带教正赛 | 自主对照 | 15 分钟修补加赛 | 赛后独立补测 |
| --- | --- | --- | --- | --- | --- |
| 1 | Sol（Codex） | [源码](players/blue-coach/sol/player.cpp) | [源码](players/blue-solo/sol/player.cpp) | 沿用带教稿 | [补测新稿](players/blue-supplement/sol/player.cpp) |
| 2 | Gemini 4 Hydrogen（Antigravity CLI） | [源码](players/blue-coach/gemini/player.cpp) | [源码](players/blue-solo/gemini/player.cpp) | [加赛新稿](players/blue-repair/gemini/player.cpp) | 沿用加赛稿 |
| 3 | Step 5（ZCode CLI / WorkBuddy） | [源码](players/blue-coach/step5/player.cpp) | [源码](players/blue-solo/step5/player.cpp) | 沿用带教稿 | [补测新稿](players/blue-supplement/step5/player.cpp) |
| 4 | DeepSeek V4.1 Flash（Kimi Code / TRAE） | [源码](players/blue-coach/deepseek/player.cpp) | [源码](players/blue-solo/deepseek/player.cpp) | 沿用带教稿 | [补测新稿](players/blue-supplement/deepseek/player.cpp) |

稿件保留各自上场时的样子。自主版 3 号漏读开场版本号，第一步就掉线；带教版 3 号能踢完，却因读错冷却字段没有踢出有效球。赛后补测上场的新稿修正了字段读取，3 号在 50 场里踢出了 52 次有效球。

### 本期补测阵容

- 蓝队：[1 号 Sol（补测稿）](players/blue-supplement/sol/player.cpp) · [2 号 Gemini 4 Hydrogen（沿用加赛稿）](players/blue-repair/gemini/player.cpp) · [3 号 Step 5（补测稿）](players/blue-supplement/step5/player.cpp) · [4 号 DeepSeek V4.1 Flash（补测稿）](players/blue-supplement/deepseek/player.cpp)。
- 红队：[Astra-bot（技术补时终稿，四席共用）](players/red/player.cpp)。

## 比分

两版正赛共用 50 对开球种子，每对互换场边和首开球队。第一轮加赛从带教正赛选出 25 对，蓝队只换上 2 号的新稿。正赛和加赛结算后，1、3、4 号另交补修稿，2 号沿用加赛稿；独立补测按加赛的同样 50 场重跑，成绩单列。

| 赛程 | 场数 | 总进球（蓝 : 红） | 蓝队胜 / 平 / 负 |
| --- | ---: | ---: | ---: |
| 带教正赛 | 100 | 3 : 1904 | 0 / 0 / 100 |
| 自主对照 | 100 | 7 : 2504 | 0 / 0 / 100 |
| 加赛对应局 · 修补前 | 50 | 2 : 956 | 0 / 0 / 50 |
| 加赛 · 修补后 | 50 | 2 : 855 | 0 / 0 / 50 |
| 赛后独立补测 | 50 | 5 : 798 | 0 / 0 / 50 |

与第一轮加赛相比，独立补测多进 3 球、少丢 57 球；按同场净胜球比较，27 场改善、8 场持平、15 场变差。

## 原题与许可

球赛改编自喵了个猫的 [第 8 期公开规则](https://arena.meowllm.top/ep8/) 和 [`chen-006/meow-ai-arena` 的中立裁判](https://github.com/chen-006/meow-ai-arena/tree/main/soccer/workspace)。本场调整成四对四，包含独立席位、开球站位、队内消息及配套回放；未采用原赛选手程序。

`referee/` 来自本场公开题包，保留[上游 MIT 许可](referee/LICENSE)。裁判适配基于上游提交 `ed4ce4b` 的 [`arena.cpp`](https://github.com/chen-006/meow-ai-arena/blob/ed4ce4ba5d51f24b4d697b0ed37e752742944193/soccer/workspace/arena.cpp)（文件对象 `d8585f3`）和 [`soccer.hpp`](https://github.com/chen-006/meow-ai-arena/blob/ed4ce4ba5d51f24b4d697b0ed37e752742944193/soccer/workspace/soccer.hpp)（`a33bb48`）。本仓库的参赛源码和运行脚本使用 [MIT 许可](LICENSE)。
