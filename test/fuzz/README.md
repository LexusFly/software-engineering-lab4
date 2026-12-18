# 模糊测试记录（实验四 2.2 第 3 项）

## 工具选择

使用 **libFuzzer**（LLVM 自带、覆盖率引导的 fuzzing 引擎）加 **AddressSanitizer**。
手册以 afl++ 为例，但本机 `brew install afl++` 需要连带安装 llvm@22、z3、lld、
python 等 8 个依赖（macOS 上约 1 GB 的 LLVM 工具链），在实验时限内无法完成；手册
允许选用其他模糊测试工具，libFuzzer 与 AFL 同属覆盖率引导的模糊测试工具，因此改用它。

本机 Xcode 命令行工具的 clang 17 缺少 libFuzzer 运行时库
（`libclang_rt.fuzzer_osx.a`），所以从 llvm-project 的 `compiler-rt/lib/fuzzer`
取源文件自行编译成 `libFuzzer.a`：

```sh
# 在存放 libFuzzer 源码的目录执行（该目录下有 Fuzzer*.cpp / *.h）
clang++ -std=c++17 -O1 -g -fno-omit-frame-pointer -I. -c Fuzzer*.cpp  # 排除 *Windows*、*Msvc*
ar rcs libFuzzer.a Fuzzer*.o
```

## 测试目标

`code/tests/fuzz_target.cpp` 的 `LLVMFuzzerTestOneInput` 同时调用：

1. `ticket::ParseTime`（业务入口：活动查询的时间条件解析）；
2. `ticket::PlantedBufferOverflow`（实验四主动植入的缺陷：把输入拷入 16 字节缓冲区）。

## 编译与运行（修复前版本）

修复前的缺陷代码保存在 `code/src/planted_defects.cpp` 的提交历史中，本次复现把
修复前的函数体放在临时文件 `prefix_planted.cpp` 里编译（未纳入项目构建）：

```sh
# 在 code/ 目录下编译目标
cd code
clang++ -std=c++17 -g -O1 -fsanitize=fuzzer-no-link,address -I. \
        tests/fuzz_target.cpp src/domain.cpp /tmp/prefix_planted.cpp \
        /tmp/fuzzer-src/libFuzzer.a -o build/fuzz_target_prefix
cd ..

# 在仓库根目录运行，语料与崩溃样例放在仓库根的 test/fuzz/ 下
mkdir -p test/fuzz/crashes test/fuzz/corpus
code/build/fuzz_target_prefix -max_total_time=30 -max_len=64 \
        -artifact_prefix=test/fuzz/crashes/ test/fuzz/corpus
```

（修复后的项目版本把 `prefix_planted.cpp` 换成 `src/planted_defects.cpp` 即可复现
"修复后不再崩溃"；同样链接 libFuzzer.a。）

## 发现并复现的崩溃

libFuzzer 运行约 30 秒即发现崩溃，自动写出最小用例：

```
test/fuzz/crashes/crash-bee5011b6f58494e8129e2e223f97cd9aeb1eea7
```

内容（17 字节）：`HHHHHHHHHHHHHHA_\0`（14 个 `H`、`A_`、结束符），超出 16 字节缓冲区。

复现：

```sh
code/build/fuzz_target_prefix test/fuzz/crashes/crash-bee5011b6f58494e8129e2e223f97cd9aeb1eea7
```

AddressSanitizer 报 `stack-buffer-overflow`，栈顶为 `strcpy`，位于
`ticket::PlantedBufferOverflow`（修复前 `planted_defects.cpp:29`）。完整输出见
`crash_repro_prefix.log`，挖掘过程见 `fuzz_prefix.log`。

修复后（`strncpy` 截断并补结束符）用同一输入运行已不崩溃：
`crash_repro_fixed.log`；再跑 30 秒也未见崩溃。

## 文件说明

| 文件 | 内容 |
| --- | --- |
| `crashes/crash-*.…` | 能触发崩溃的最小测试用例 |
| `fuzz_prefix.log` | 修复前 libFuzzer 运行日志（含发现崩溃的过程） |
| `crash_repro_prefix.log` | 修复前版本的 ASan 复现栈 |
| `crash_repro_fixed.log` | 修复后版本同一输入的运行结果 |
| `corpus/` | libFuzzer 语料目录（首次运行自动生成） |
