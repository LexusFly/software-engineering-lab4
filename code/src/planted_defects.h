// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 实验四：为评估静态分析工具、模糊测试工具主动植入的缺陷（CWE 分类）。
// 这些函数不参与业务调用，仅用于：
//  1) 检验各分析工具能否报告真实缺陷（true positive）；
//  2) 模糊测试发现并复现崩溃；
//  3) 作为"缺陷修复"章节的修复对象。

#ifndef CODE_SRC_PLANTED_DEFECTS_H_
#define CODE_SRC_PLANTED_DEFECTS_H_

namespace ticket {

// CWE-401：申请的内存未释放。
int PlantedLeak();

// CWE-415：同一块内存释放两次。
int PlantedDoubleFree();

// CWE-476：未判空即解引用。
int PlantedNullDeref(const char* data);

// CWE-120：向固定大小缓冲区拷贝超长输入。
int PlantedBufferOverflow(const char* input);

// CWE-416：释放后继续使用。
int PlantedUseAfterFree();

// CWE-369：除数为 0。
int PlantedDivisionByZero(int divisor);

// CWE-134：用户输入作为格式化串。
int PlantedFormatString(const char* input);

}  // namespace ticket

#endif  // CODE_SRC_PLANTED_DEFECTS_H_
