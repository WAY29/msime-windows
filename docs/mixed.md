# 全拼混输增强版

这是水杉输入法 Windows 版的个人维护分支。修改位于 `engine/quanpin`，对应 [上游需求 #1755](https://github.com/metasequoiaime/msime-windows/issues/1755)。全拼模式下，在句中将部分音节简写成首字母或 `zh`、`ch`、`sh`，已有整词先匹配，再由整句模型组合不同词段。短词、同音词和长串首字母仍会有歧义。

## 安装和重装

1. 先安装与增强包基础版本一致的 [官方 Windows x64 正式版](https://github.com/metasequoiaime/msime-windows/releases)。例如 `0.15.0-mixed.2` 搭配官方 `v0.15.0`。已有对应版本可直接继续。升级前请用水杉的备份功能导出重要个人数据。
2. 解压整个增强包，退出水杉设置。在普通用户桌面运行 `Install.cmd`，检查显示的版本后确认 Windows 管理员提示。安装器校验并更换 `Program Files` 下的 `MetasequoiaImeServer.exe` 和 `MetasequoiaImeSettings.exe`。原有输入方案、词库、配置和 TSF 组件继续使用。仅检查兼容性可在解压目录运行 `powershell.exe -NoProfile -File .\Install.ps1 -Check`。
3. 在水杉设置里选全拼，开启 Trigram 或已下载的万象整句。可用 `ymykn` 测试「有没有可能」，用 `ewenfanyiczwen` 测试「俄文翻译成中文」。

此构建未签名，使用普通用户权限，管理员窗口可能看不到候选。请核实下载来源和哈希。脚本使用官方安装器创建的普通权限看护任务重启服务。替换或启动失败时会尝试回滚，成功后删除临时回滚文件。要恢复官方版，使用相同版本的官方安装器覆盖安装。官方更新会替换增强版，需要再用匹配新版本的增强包。可用以下命令查看运行中的 Server 版本。

```powershell
(Get-Process MetasequoiaImeServer).MainModule.FileVersionInfo.ProductVersion
```

## 四元字模型（实验）

默认关闭，仅在全拼方案下生效。模型在本地根据前面至多三个汉字估计下一字和句尾的概率，配合 Trigram 调整全拼、混拼和简拼的整句排序。混拼时只对入围的整句计算万象搭配分，纯简拼另提高字模型权重。整词精确命中仍然优先。部分同音、同首字母的句子可能排错。

混拼时会再检查一处容易连读的音节。比如 `nimqunli` 可以按 `ni'm'qu'n'li` 读成「你们去哪里」，`nsmshsj` 中的 `sh` 可以分给「时候」两个字。手动加撇号可固定切分。整句排到前面时仍能选择较短的词，继续输入余下的字母。

1. 如已持有模型，将 `zh-chat.fast` 放在水杉数据目录的 `models\char4\` 下。文件为 91,638,922 字节，SHA-256 为 `e0583844e83797425db5522b4eca592358a237a6b59de25822aa86b561426743`。模型未随安装包分发。
2. 打开水杉设置的「整句与云候选」，下载并启用「Trigram 模型整句」，再打开「四元字模型（实验）」。模型缺失或 Trigram 关闭时开关置灰。手工替换文件后重新打开设置，关闭再打开此项以重新加载。
3. 关闭此项即可恢复原排序。它对应 `config.toml` 中 `[association]` 的 `sentence_char4`。切换它不会重写词库或替换候选中的代词。

字模型从 OPUS OpenSubtitles 2018 简体中文字幕和 Tatoeba 对话片段分别统计一至四元频次，做折扣和平滑后将两份对数概率按 1 和 0.25 的权重相加。没有使用个人输入记录。模型与原有的神经网络整句开关独立。

## 手动构建

在 fork 的 **Actions → Mixed pinyin → Run workflow** 选择 `mixed`。Windows 任务检出当前源码和子模块，读取本分支历史中最近的正式版标签，运行输入会话测试、构建 Server 并生成 `msime-…-x64` 安装包。产物在该次运行的 Artifacts 下载。手动构建不会发布 Release 或修改上游。若 Actions 已过期，重新运行即可。

## 本地迭代水杉输入法插件（WSL）

这里的 **TSF 是微软的文本服务框架，TIP 是接入该框架的水杉插件**。以下流程只构建水杉自己的 `MetasequoiaImeTsf.dll`，不修改 Windows TSF、Steam、游戏、Server、设置程序或输入法配置。这是未签名的开发构建，不是发版或完整安装包。

1. **准备一次**：Windows x64 已通过官方安装器安装同基础版本的水杉，两套插件都已注册。使用可互操作的 x86-64 WSL、`uv`、Git（含正式版标签）、`curl`、`tar`、`xz`、`dpkg-deb`、可访问 GitHub API 的 `gh`。以普通用户运行。请先确认自己信任工作树的源码，脚本包含未提交改动。
2. **构建、测试、只读预检**：在仓库根目录执行以下命令。`17` 是文件版本第四段，下一次交付可改为 `18`。前三段与 `mixed.yml` 相同，来自当前历史最近的正式版标签。

   ```bash
   uv run --script scripts/mixed/tip-wsl/build.py 17
   ```

   首次下载并校验 [工具与 SDK 摘要](../scripts/mixed/tip-wsl/downloads.txt)。LLVM-MinGW 兼容处理和版本写入都在用户缓存的源码副本进行，不修改工作树。Ninja 按依赖增量构建，仍每次运行两套 Windows 测试、DLL 加载检查和 x86 异常保护测试。工具和中间产物在 `${XDG_CACHE_HOME:-$HOME/.cache}/msime-mixed/tip-20261215/`。需要完全重建时，另设一个空的 `XDG_CACHE_HOME` 再运行。构建或预检失败时先修复，不要安装旧包。
3. **需要实测才安装**：脚本将两套 DLL 和带 SHA256 的 `Switch-Tip.ps1` 放在 Windows 当前用户的本地应用数据目录下 `msime-mixed\tip-<版本>-<摘要>\`。不带参数运行该 PowerShell 脚本只检查。核对输出的两条路径、版本和来源，退出受测应用，确认要系统范围切换时才执行构建末尾打印的 **`-Apply`** 命令并允许管理员提示。
4. **验证或回滚**：重新启动受测应用。回滚时对同一份 `Switch-Tip.ps1` 将 `-Apply` 换成 **`-Rollback`**，然后重启受测应用。保留这个包和原版本目录。切换不会卸载旧进程中已经加载的 DLL。

脚本从水杉 CLSID 的 64 位和 32 位注册视图读取原插件路径，与 Windows 查询到的[官方安装布局](../installer/msime_setup.iss#L58-L59)交叉校验。非标准目录、重解析点或摘要不符时停止。安装时为两套插件新建版本目录，保留旧 DLL 和回滚信息；两套都就绪后才切换水杉自己的 `InprocServer32`。第二套切换失败时尝试恢复第一套。回滚拒绝覆盖之后安装的其他版本。不要把注册路径改到用户可写的构建目录。

## 本地评测

`bench-mixed` 是单独的评测工具。把 `msime.db`、`dict_pinyin.dat`、`sentence-model.safetensors`、`sc.lm` 和 `wanxiang-lts-zh-hans.gram` 复制到同一个 `data` 目录，在里面新建空的 `user` 子目录。评测工具在 `data` 根目录查找可选的 `zh-chat.fast`，找到时加载字模型，移走时使用原有评分。使用副本，避免影响日常词库。输入文件是 UTF-8 TSV，带标题行，前三列依次为样例编号、分组和按键串。

```powershell
.\bench_mixed.exe data cases.tsv
```

结果包括前三候选、首选读音、输入切分和每一键同步返回的耗时（纳秒）。程序启用 Trigram、Unigram、万象 LTS、神经速度档和长词前缀补全，不等待神经模型后台重排，不上屏、不学习。默认关闭纠错。

## 同步官方正式版

`origin` 指向个人 fork，`upstream` 指向官方仓库。首次从 fork 克隆后加一次上游地址。

```bash
git remote add upstream https://github.com/metasequoiaime/msime-windows.git
```

以下命令用 `v0.15.0` 演示，更新时替换成实际目标正式版标签。合并时处理冲突，核对官方目录、依赖和看护任务是否变化，并在推送后重新构建和验证。

```bash
git switch mixed
git fetch upstream --tags
git merge v0.15.0
git submodule update --init --recursive
git push origin mixed v0.15.0
```

上游的 `develop` 可用于跟踪未发布改动。只同步 `develop` 不会更新独立的 `mixed` 分支。增强版沿用上游 GPL-3.0 许可，详见 `LICENSE` 和 `THIRD_PARTY_NOTICES.txt`。
