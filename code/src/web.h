// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// Web 表现层：内置一个极简 HTTP 服务器，用浏览器操作。
// 对应实验二包图中的“Web 页面”，复用 services 与 store 两层。

#ifndef CODE_SRC_WEB_H_
#define CODE_SRC_WEB_H_

#include <string>

namespace ticket {

// 在 port 上启动 Web 界面，阻塞运行直到进程被中断。
int RunWeb(const std::string& db_path, bool seed, int port);

}  // namespace ticket

#endif  // CODE_SRC_WEB_H_
