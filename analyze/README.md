# 软件分析记录（实验四 2.1）

本目录保存三种分析手段的结果，均针对**修复前**的代码版本（植入缺陷后、修复前），
原始输出一并保留，便于核对。

| 手册要求的工具 | 实际使用的工具 | 版本 | 原始输出 |
| --- | --- | --- | --- |
| CppCheck | cppcheck | 2.23.0 | `CppCheck/cppcheck.xml` |
| 大语言模型 | DeepSeek 编码助手（DeepSeek Harness） | deepseek-flash | `ChatGPT/*.json` |
| ESBMC（形式化） | Clang Static Analyzer（替代） | clang 17（Xcode CLT） | `ESBMC/clang-analyzer.txt` |

## 1. CppCheck

运行方式（在 `code/` 目录下）：

```sh
cppcheck --enable=all --inconclusive --std=c++17 -I. \
         --xml --output-file=../analyze/CppCheck/cppcheck.xml src tests
```

* `--enable=all`：开启所有检查类别（含 style、performance、portability 等）。
* `--inconclusive`：同时输出不确定的结论，避免漏报。
* `--xml`：机器可读，便于筛出 `id`、`severity`、`file/line`。

修复前结果（去掉 `missingIncludeSystem` 等提示后共 25 条）：3 个 `error`
（memleak、doubleFree、deallocret）、5 个 `warning`（objectIndex ×4、nullPointerRedundantCheck）、
16 个 `style`、1 个 `performance`。其中 4 条 `objectIndex` 经人工核对为误报（见
`CppCheck/false_positive.json`），其余真实缺陷与代码质量问题记录在
`CppCheck/true_positive.json`。

修复后复跑结果见 `CppCheck/after_fix.xml`：3 个 error 全部消失；
剩余 4 个 warning 为同一组 `objectIndex` 误报，style 类提示不影响正确性。

## 2. 大语言模型（ChatGPT）

手册示例目录名为 `ChatGPT`，本项目实际使用的是 DeepSeek 编码助手，目录名沿用示例。

使用的 prompt：

> 你是代码审计助手。请阅读 `code/` 下的 C++17 源码（`src/*.cpp`、`src/*.h`、
> `tests/*.cpp`），从以下方面检查缺陷：内存与资源管理、空指针与越界、输入校验、
> CSV/命令/格式化串注入、认证与会话安全（Cookie、密码存储）、临时文件与文件权限。
> 对每个问题给出 CWE 编号、名称、文件、行号、对应代码片段、判断依据和严重程度；
> 只报告有把握的问题；最后把结论分成"真实缺陷"和"疑似误报"两类。
> 不要修改代码，不要泛泛而谈代码风格。

模型逐函数审计时指出了全部 7 个植入缺陷，另外还发现 4 个真实缺陷：导出名单的 CSV
注入、固定临时文件路径、会话 Cookie 缺少 HttpOnly/SameSite、`tone` 变量死存储
（对应报告第 4 章的修复项）。按手册"每个工具最多记录 5 条"，`ChatGPT/true_positive.json`
只保留 5 个植入缺陷作为样本。
模型另有 2 个疑似结论经核对为误报（`ChatGPT/false_positive.json`），例如它把
`ActivityDao::Search` 的 SQL 字符串拼接误判为注入，实际输入全部走 `?` 参数绑定。
这说明大模型结果必须结合源码与工具复核，不能直接采信。

## 3. 形式化工具（ESBMC → Clang Static Analyzer）

`brew info esbmc` 显示 macOS 版 ESBMC 依赖 llvm@22、z3、bitwuzla、boost 等 8 个组件，
本机安装后仍须额外拉取 LLVM 工具链（约 1 GB），在实验时限内不可行；实验手册 2.1 允许
"因项目规模、语言、特性等原因无法使用形式化工具的，则需要另选一个静态分析工具"。
因此改用 **Clang Static Analyzer**（`clang++ --analyze`，Xcode 命令行工具自带）。

运行方式（在 `code/` 目录下，逐个源文件）：

```sh
for f in src/*.cpp; do
  clang++ --analyze -std=c++17 -I. -Xanalyzer -analyzer-output=text "$f" -o /dev/null
done
```

修复前共 8 条 warning：4 条为植入缺陷（`unix.Malloc` 内存泄漏/重复释放/释放后使用、
`core.NullDereference`），2 条 `deadcode.DeadStores` 为真实小缺陷，2 条 `unix.Stream`
（`web.cpp:773` 的 `fread` 循环）经核对为误报。记录见
`ESBMC/true_positive.json`、`ESBMC/false_positive.json` 与 `ESBMC/clang-analyzer.txt`。
修复后复跑为 0 条 warning（`ESBMC/after_fix.txt`）。

## 说明

* JSON 中的行号为**修复前**代码的行号；修复后行号有偏移（例如 `services.cpp` 增加了
  `CsvField` 辅助函数，`web.cpp` 增加了若干头文件与临时文件逻辑）。
* 每个工具只记录最多 5 条，且尽量覆盖不同类型。
