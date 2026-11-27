// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 领域模型的枚举序列化、状态机与时间工具实现。

#include "src/domain.h"

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

namespace ticket {
namespace {

struct RoleName {
  Role value;
  const char* text;
  const char* label;
};

const RoleName kRoleNames[] = {
    {Role::kParticipant, "PARTICIPANT", "参与者"},
    {Role::kPublisher, "PUBLISHER", "发布者"},
    {Role::kChecker, "CHECKER", "检票人员"},
    {Role::kAdmin, "ADMIN", "平台管理员"},
};

}  // namespace

std::string ToString(Role role) {
  for (const auto& item : kRoleNames) {
    if (item.value == role) return item.text;
  }
  return "PARTICIPANT";
}

std::string ToString(MemberTag tag) {
  return tag == MemberTag::kClub ? "CLUB" : "EXTERNAL";
}

std::string ToString(ActivityStatus status) {
  switch (status) {
    case ActivityStatus::kDraft:
      return "DRAFT";
    case ActivityStatus::kPending:
      return "PENDING";
    case ActivityStatus::kPublished:
      return "PUBLISHED";
    case ActivityStatus::kCancelled:
      return "CANCELLED";
    case ActivityStatus::kFinished:
      return "FINISHED";
  }
  return "DRAFT";
}

std::string ToString(RegistrationStatus status) {
  switch (status) {
    case RegistrationStatus::kWaiting:
      return "WAITING";
    case RegistrationStatus::kConfirmed:
      return "CONFIRMED";
    case RegistrationStatus::kCheckedIn:
      return "CHECKED_IN";
    case RegistrationStatus::kAbsent:
      return "ABSENT";
    case RegistrationStatus::kCancelled:
      return "CANCELLED";
  }
  return "WAITING";
}

bool ParseRole(const std::string& text, Role* out) {
  for (const auto& item : kRoleNames) {
    if (text == item.text) {
      *out = item.value;
      return true;
    }
  }
  return false;
}

bool ParseMemberTag(const std::string& text, MemberTag* out) {
  if (text == "CLUB") {
    *out = MemberTag::kClub;
    return true;
  }
  if (text == "EXTERNAL") {
    *out = MemberTag::kExternal;
    return true;
  }
  return false;
}

bool ParseActivityStatus(const std::string& text, ActivityStatus* out) {
  const ActivityStatus all[] = {
      ActivityStatus::kDraft, ActivityStatus::kPending,
      ActivityStatus::kPublished, ActivityStatus::kCancelled,
      ActivityStatus::kFinished};
  for (auto item : all) {
    if (ToString(item) == text) {
      *out = item;
      return true;
    }
  }
  return false;
}

bool ParseRegistrationStatus(const std::string& text, RegistrationStatus* out) {
  const RegistrationStatus all[] = {
      RegistrationStatus::kWaiting, RegistrationStatus::kConfirmed,
      RegistrationStatus::kCheckedIn, RegistrationStatus::kAbsent,
      RegistrationStatus::kCancelled};
  for (auto item : all) {
    if (ToString(item) == text) {
      *out = item;
      return true;
    }
  }
  return false;
}

std::string Label(Role role) {
  for (const auto& item : kRoleNames) {
    if (item.value == role) return item.label;
  }
  return "参与者";
}

std::string Label(MemberTag tag) {
  return tag == MemberTag::kClub ? "社团成员" : "外部人员";
}

std::string Label(ActivityStatus status) {
  switch (status) {
    case ActivityStatus::kDraft:
      return "草稿";
    case ActivityStatus::kPending:
      return "待审核";
    case ActivityStatus::kPublished:
      return "已发布";
    case ActivityStatus::kCancelled:
      return "已取消";
    case ActivityStatus::kFinished:
      return "已结束";
  }
  return "草稿";
}

std::string Label(RegistrationStatus status) {
  switch (status) {
    case RegistrationStatus::kWaiting:
      return "候补中";
    case RegistrationStatus::kConfirmed:
      return "已报名";
    case RegistrationStatus::kCheckedIn:
      return "已签到";
    case RegistrationStatus::kAbsent:
      return "缺席";
    case RegistrationStatus::kCancelled:
      return "已取消";
  }
  return "候补中";
}

bool CanTransition(RegistrationStatus from, RegistrationStatus to) {
  if (from == to) return false;
  switch (from) {
    case RegistrationStatus::kWaiting:
      return to == RegistrationStatus::kConfirmed ||
             to == RegistrationStatus::kCancelled;
    case RegistrationStatus::kConfirmed:
      return to == RegistrationStatus::kCancelled ||
             to == RegistrationStatus::kCheckedIn ||
             to == RegistrationStatus::kAbsent;
    case RegistrationStatus::kCheckedIn:
    case RegistrationStatus::kAbsent:
    case RegistrationStatus::kCancelled:
      return false;
  }
  return false;
}

bool IsTerminal(RegistrationStatus status) {
  return status == RegistrationStatus::kCheckedIn ||
         status == RegistrationStatus::kAbsent ||
         status == RegistrationStatus::kCancelled;
}

Timestamp Now() { return static_cast<Timestamp>(std::time(nullptr)); }

Timestamp AddSeconds(Timestamp base, std::int64_t seconds) {
  return base + seconds;
}

std::string FormatTime(Timestamp value) {
  std::time_t raw = static_cast<std::time_t>(value);
  std::tm local{};
  localtime_r(&raw, &local);
  char buffer[32] = {0};
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", &local);
  return buffer;
}

bool ParseTime(const std::string& text, Timestamp* out) {
  std::tm tm_value{};
  const char* formats[] = {"%Y-%m-%d %H:%M", "%Y-%m-%d %H:%M:%S", "%Y-%m-%d"};
  for (const char* format : formats) {
    std::memset(&tm_value, 0, sizeof(tm_value));
    tm_value.tm_isdst = -1;
    if (strptime(text.c_str(), format, &tm_value) == nullptr) continue;
    std::time_t raw = std::mktime(&tm_value);
    if (raw == static_cast<std::time_t>(-1)) continue;
    *out = static_cast<Timestamp>(raw);
    return true;
  }
  return false;
}

std::string FormatMoney(std::int64_t cents) {
  char buffer[32] = {0};
  std::snprintf(buffer, sizeof(buffer), "%" PRId64 ".%02" PRId64, cents / 100,
                cents % 100);
  return buffer;
}

}  // namespace ticket
