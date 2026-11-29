# 活动票务与报名系统（实验三：软件实现与构建）

按实验二的 UML 设计实现的活动票务与报名系统，C++17 + SQLite3 + 命令行界面。
源码共 2824 行（`src/` 下 11 个文件），另有 147 行规则自测。

## 目录结构

```
code/
├── Makefile
├── src/
│   ├── domain.h / .cpp      领域模型：5 个实体、5 个枚举、状态机、时间与金额
│   ├── crypto.h / .cpp      SHA-256、口令加盐散列、姓名加密（REQ-017）、验证码
│   ├── store.h / .cpp       数据访问层：SQLite 封装 + 5 个 DAO（包图的 DAO 包）
│   ├── services.h / .cpp    业务逻辑层：7 个模块（包图的业务逻辑层）
│   ├── cli.h / .cpp         表现层：菜单驱动的命令行界面与演示流程
│   ├── web.h / .cpp         表现层：内置 HTTP 服务器与网页渲染
│   └── main.cpp             入口与参数解析
└── tests/test_rules.cpp     规则自测：状态机、加密往返、限额、候补顺位
```

分层与实验二包图一致：`cli` 只调用 `services`，`services` 只通过 `store` 读写数据库，
`domain` 被各层共用，不反向依赖。

## 构建与运行

```bash
make            # 生成 build/ticket_app
make test       # 编译并运行规则自测
make demo       # 跑一遍脚本化演示（报名 → 候补 → 顺延 → 签到 → 统计）
make lint       # cpplint 风格检查（需先 pip install cpplint）
```

依赖：clang++（或 g++）支持 C++17、系统自带 SQLite3 开发库（macOS SDK 已带）。

## 两种界面

### 浏览器界面（推荐演示用）

```bash
./build/ticket_app --db ticket.db --seed --web 8080
```

然后浏览器打开 <http://127.0.0.1:8080>。页面包括：登录/注册、活动查询与报名、
我的报名（取消、确认候补、查看验证码）、发布活动、审核发布、验票、统计与黑名单、
操作日志、导出报名名单 CSV。`src/web.cpp` 是内置的极简 HTTP 服务器（POSIX socket），
不依赖任何第三方库。

### 命令行界面

```bash
./build/ticket_app --db ticket.db --seed
```

`--seed` 会写入 5 个演示账号（密码均为 `123456`）：

| 学号 | 姓名 | 角色 | 身份标签 |
|---|---|---|---|
| 221098218 | 凌志豪 | 管理员 | 社团成员 |
| 221098219 | 张三 | 参与者 | 社团成员 |
| 221098220 | 李四 | 参与者 | 外部人员 |
| 221098221 | 王五 | 发布者 | 外部人员 |
| 221098222 | 赵六 | 检票人员 | 社团成员 |

登录后按角色进入不同菜单：参与者可查询、报名、取消、确认候补；发布者可建活动、
提交审核；管理员可审核发布、取消活动、看统计、管黑名单、查日志、导出名单；检票人员
按验证码核验签到。

## 与需求、UML 的对应

| UML 元素 | 代码位置 | 对应需求 |
|---|---|---|
| `User` / `Role` / `MemberTag` | `domain.h`、`services.cpp: AuthService` | REQ-001 ~ REQ-003 |
| `Activity` | `domain.h`、`services.cpp: ActivityService` | REQ-004 ~ REQ-007 |
| `Registration` | `domain.h`、`services.cpp: RegistrationService` | REQ-008 ~ REQ-015、REQ-027 |
| `TicketCode` | `domain.h`、`services.cpp: CheckinService` | REQ-016 |
| `OperationLog` | `domain.h`、`services.cpp: LogService` | REQ-021 |
| 状态图 | `domain.cpp: CanTransition` | REQ-027 |
| 分层与七模块 | `store.cpp`、`services.cpp` | 包图 |

设计取舍：名额分档（社团 / 外部）在报名时按用户标签取对应配额；名额扣减与报名记录
创建在同一事务内完成，靠 `UNIQUE(user_id, activity_id)` 约束拦截重复报名；候补顺位用
`queue_no` 排序，转正时写入 `confirm_deadline`，超时由 `ExpireConfirmations()` 统一
取消并顺延下一位；缺席累计 3 次自动进黑名单。

## 代码风格

采用 Google C++ 风格（2 空格缩进、80 列、`CamelCase` 函数、成员变量尾随下划线），
用 clang-format 统一格式，`cpplint` 检查，当前 0 告警：

```bash
clang-format -i -style='{BasedOnStyle: Google, ColumnLimit: 80}' src/*.cpp src/*.h
cpplint --linelength=80 src/*.cpp src/*.h
```

## 关于大模型辅助

代码由大模型生成初稿，逐文件人工阅读、编译、测试后保留；测试用例与演示流程用于验证
行为，最终以编译与运行结果为准。
