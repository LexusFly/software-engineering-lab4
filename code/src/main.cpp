// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 程序入口：解析命令行参数，决定进入交互界面还是演示流程。

#include <iostream>
#include <string>

#include "src/cli.h"

namespace {

void PrintUsage() {
  std::cout << "用法：ticket_app [--db 数据库文件] [--seed] [--demo]\n"
               "  --db    指定 SQLite 文件，默认 ticket.db\n"
               "  --seed  写入 5 个演示账号（密码 123456）\n"
               "  --demo  跑一遍脚本化的报名、候补、签到流程\n";
}

}  // namespace

int main(int argc, char* argv[]) {
  std::string db_path = "ticket.db";
  bool seed = false;
  bool demo = false;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--db" && i + 1 < argc) {
      db_path = argv[++i];
    } else if (arg == "--seed") {
      seed = true;
    } else if (arg == "--demo") {
      demo = true;
    } else if (arg == "--help" || arg == "-h") {
      PrintUsage();
      return 0;
    } else {
      std::cout << "未知参数：" << arg << "\n";
      PrintUsage();
      return 2;
    }
  }
  if (demo) {
    return ticket::RunDemo(db_path, &std::cout);
  }
  return ticket::RunApp(db_path, seed, &std::cin, &std::cout);
}
