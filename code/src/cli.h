// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 表现层：命令行界面入口。图形界面不做强制要求，这里以菜单驱动实现
// 实验二中七张 UI 草图对应的操作流程。

#ifndef CODE_SRC_CLI_H_
#define CODE_SRC_CLI_H_

#include <istream>
#include <ostream>
#include <string>

namespace ticket {

class Database;

// 启动命令行应用；seed 为 true 时写入演示数据。
int RunApp(const std::string& db_path, bool seed, std::istream* in,
           std::ostream* out);

// 写入 5 个演示账号（密码均为 123456），供命令行与 Web 界面共用。
void SeedDemoData(Database* db, std::ostream* out);

// 跑一段脚本化的演示流程，便于在实验报告中展示运行结果。
int RunDemo(const std::string& db_path, std::ostream* out);

}  // namespace ticket

#endif  // CODE_SRC_CLI_H_
