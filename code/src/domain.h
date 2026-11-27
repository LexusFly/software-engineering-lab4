// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 领域模型：与实验二 UML 类图中的实体一一对应。
// 只放数据结构、枚举的序列化与状态机校验，不含数据库与业务逻辑。

#ifndef CODE_SRC_DOMAIN_H_
#define CODE_SRC_DOMAIN_H_

#include <cstdint>
#include <string>
#include <vector>

namespace ticket {

// 用户角色，对应 REQ-003 的权限划分。
enum class Role { kParticipant, kPublisher, kChecker, kAdmin };

// 用户类型标签，对应 REQ-002。
enum class MemberTag { kClub, kExternal };

// 活动状态，对应 REQ-004 ~ REQ-006。
enum class ActivityStatus {
  kDraft,
  kPending,
  kPublished,
  kCancelled,
  kFinished
};

// 报名状态，对应 REQ-027 状态机。
enum class RegistrationStatus {
  kWaiting,
  kConfirmed,
  kCheckedIn,
  kAbsent,
  kCancelled
};

// 时间统一用 Unix 纪元秒表示，避免时区歧义。
using Timestamp = std::int64_t;

std::string ToString(Role role);
std::string ToString(MemberTag tag);
std::string ToString(ActivityStatus status);
std::string ToString(RegistrationStatus status);

bool ParseRole(const std::string& text, Role* out);
bool ParseMemberTag(const std::string& text, MemberTag* out);
bool ParseActivityStatus(const std::string& text, ActivityStatus* out);
bool ParseRegistrationStatus(const std::string& text, RegistrationStatus* out);

// 中文标签，供命令行界面展示。
std::string Label(Role role);
std::string Label(MemberTag tag);
std::string Label(ActivityStatus status);
std::string Label(RegistrationStatus status);

// 状态机：仅允许实验二状态图中定义的转换。
bool CanTransition(RegistrationStatus from, RegistrationStatus to);
bool IsTerminal(RegistrationStatus status);

// 时间工具。
Timestamp Now();
Timestamp AddSeconds(Timestamp base, std::int64_t seconds);
// 格式化为 "2026-11-29 23:59"。
std::string FormatTime(Timestamp value);
// 接受 "2026-11-29 23:59" 或 "2026-11-29"。
bool ParseTime(const std::string& text, Timestamp* out);
// 金额以“分”为单位保存，这里转换为 "12.50" 形式。
std::string FormatMoney(std::int64_t cents);

struct User {
  std::int64_t id = 0;
  std::string student_no;
  std::string name;         // 明文姓名，仅在内存中；落库前加密
  std::string name_cipher;  // 入库后的密文（REQ-017）
  std::string password_hash;
  std::string salt;
  Role role = Role::kParticipant;
  MemberTag tag = MemberTag::kExternal;
  int absence_count = 0;
  bool blacklisted = false;
};

struct Activity {
  std::int64_t id = 0;
  std::int64_t publisher_id = 0;
  std::string title;
  std::string description;
  std::string location;
  Timestamp start_time = 0;
  Timestamp signup_deadline = 0;
  std::int64_t price_cents = 0;
  int quota_club = 0;
  int quota_external = 0;
  ActivityStatus status = ActivityStatus::kDraft;
};

struct Registration {
  std::int64_t id = 0;
  std::int64_t user_id = 0;
  std::int64_t activity_id = 0;
  RegistrationStatus status = RegistrationStatus::kWaiting;
  Timestamp joined_at = 0;
  Timestamp confirm_deadline = 0;  // 候补转正的最后确认时间
  int queue_no = 0;                // 候补排队序号，已报名时为 0
};

struct TicketCode {
  std::int64_t id = 0;
  std::int64_t registration_id = 0;
  std::string code;
  bool used = false;
  Timestamp created_at = 0;
};

struct OperationLog {
  std::int64_t id = 0;
  std::int64_t user_id = 0;
  std::string action;
  std::string target_type;
  std::int64_t target_id = 0;
  Timestamp created_at = 0;
};

// 名额按标签分为两档（REQ-009）。
struct Quota {
  int club = 0;
  int external = 0;
};

// 活动查询条件（REQ-007）。
struct ActivityQuery {
  std::string keyword;
  bool has_status = false;
  ActivityStatus status = ActivityStatus::kPublished;
  bool has_from = false;
  Timestamp from = 0;
  bool has_to = false;
  Timestamp to = 0;
};

}  // namespace ticket

#endif  // CODE_SRC_DOMAIN_H_
