// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 实验四：主动植入的缺陷实现，供各分析工具与模糊测试使用。

#include "src/planted_defects.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ticket {

// CWE-401（已修复）：返回前释放申请的内存。
int PlantedLeak() {
  int* numbers = static_cast<int*>(std::malloc(sizeof(int) * 8));
  if (numbers == nullptr) return -1;
  numbers[0] = 7;
  int result = numbers[0];
  std::free(numbers);
  return result;
}

// CWE-415（已修复）：只释放一次。
int PlantedDoubleFree() {
  int* numbers = static_cast<int*>(std::malloc(sizeof(int)));
  if (numbers == nullptr) return -1;
  *numbers = 1;
  std::free(numbers);
  return 0;
}

// CWE-476（已修复）：空指针直接返回错误。
int PlantedNullDeref(const char* data) {
  if (data == nullptr) return -1;
  return data[0];
}

// CWE-120（已修复）：按缓冲区大小截断拷贝并补结束符。
int PlantedBufferOverflow(const char* input) {
  if (input == nullptr) return -1;
  char buffer[16];
  std::strncpy(buffer, input, sizeof(buffer) - 1);
  buffer[sizeof(buffer) - 1] = '\0';
  return static_cast<int>(buffer[0]);
}

// CWE-416（已修复）：先取值再释放。
int PlantedUseAfterFree() {
  int* numbers = static_cast<int*>(std::malloc(sizeof(int)));
  if (numbers == nullptr) return -1;
  *numbers = 42;
  const int value = *numbers;
  std::free(numbers);
  return value;
}

// CWE-369（已修复）：除数为 0 时返回错误。
int PlantedDivisionByZero(int divisor) {
  if (divisor == 0) return -1;
  return 100 / divisor;
}

// CWE-134：输入被当作格式化串。
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-security"
#endif
int PlantedFormatString(const char* input) {
  if (input == nullptr) return -1;
  std::printf("%s", input);
  return 0;
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

}  // namespace ticket
