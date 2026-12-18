// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 模糊测试入口（libFuzzer + AddressSanitizer）。
// 实验四：对"时间解析"与实验四主动植入的字符串拷贝缺陷做覆盖率引导的模糊测试。
// 构建：clang++ -std=c++17 -g -O1 -fsanitize=fuzzer,address -I. \
//            tests/fuzz_target.cpp src/domain.cpp src/planted_defects.cpp \
//            -o build/fuzz_target
// 运行：./build/fuzz_target -max_total_time=60 test/fuzz/corpus

#include <cstddef>
#include <cstdint>
#include <string>

#include "src/domain.h"
#include "src/planted_defects.h"

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data,
                                      std::size_t size) {
  const std::string input(reinterpret_cast<const char*>(data), size);

  // 覆盖正常业务入口：活动查询的时间条件解析。
  ticket::Timestamp timestamp = 0;
  ticket::ParseTime(input, &timestamp);

  // 覆盖实验四植入的缺陷：把任意输入拷入 16 字节缓冲区。
  ticket::PlantedBufferOverflow(input.c_str());
  return 0;
}
