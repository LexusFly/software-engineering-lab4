// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 业务逻辑层：七个模块的服务接口，对应实验二包图中的业务逻辑层。

#ifndef CODE_SRC_SERVICES_H_
#define CODE_SRC_SERVICES_H_

#include <cstdint>
#include <string>
#include <vector>

#include "src/domain.h"
#include "src/store.h"

namespace ticket {

// 当前登录会话，替代全局变量在各层之间传递身份。
struct Session {
  bool valid = false;
  std::int64_t user_id = 0;
  std::string student_no;
  std::string name;
  Role role = Role::kParticipant;
  MemberTag tag = MemberTag::kExternal;
};

// 操作日志模块（REQ-021）。
class LogService {
 public:
  explicit LogService(Database* db) : dao_(db) {}

  void Write(std::int64_t user_id, const std::string& action,
             const std::string& target_type, std::int64_t target_id);
  std::vector<OperationLog> Query(std::int64_t user_id,
                                  const std::string& action, Timestamp from,
                                  Timestamp to);

 private:
  LogDao dao_;
};

// 用户与权限模块（REQ-001 ~ REQ-003）。
class AuthService {
 public:
  AuthService(Database* db, LogService* log) : db_(db), log_(log) {}

  bool Register(const std::string& student_no, const std::string& password,
                const std::string& name, Role role, MemberTag tag,
                Session* session, std::string* error);
  bool Login(const std::string& student_no, const std::string& password,
             Session* session, std::string* error);
  bool Reload(std::int64_t user_id, Session* session, std::string* error);
  static bool Permits(Role role, const std::string& action);

 private:
  Database* db_;
  LogService* log_;
};

// 活动管理模块（REQ-004 ~ REQ-006）。
class ActivityService {
 public:
  ActivityService(Database* db, LogService* log) : dao_(db), log_(log) {}

  bool Create(const Session& actor, Activity* activity, std::string* error);
  bool SubmitForReview(const Session& actor, std::int64_t activity_id,
                       std::string* error);
  bool Approve(const Session& actor, std::int64_t activity_id,
               std::string* error);
  bool UpdateSchedule(const Session& actor, const Activity& activity,
                      std::string* error);
  bool Cancel(const Session& actor, std::int64_t activity_id,
              std::string* error);
  std::vector<Activity> ListOwn(const Session& actor);
  std::vector<Activity> ListPending(const Session& actor);

 private:
  ActivityDao dao_;
  LogService* log_;
};

// 活动查询模块（REQ-007），同时对外提供剩余名额。
class QueryService {
 public:
  explicit QueryService(Database* db) : activities_(db), registrations_(db) {}

  std::vector<Activity> Search(const ActivityQuery& query);
  int Remaining(const Activity& activity, MemberTag tag);
  int TotalRemaining(const Activity& activity);

 private:
  ActivityDao activities_;
  RegistrationDao registrations_;
};

// 报名与候补模块（REQ-008 ~ REQ-015）。
class RegistrationService {
 public:
  RegistrationService(Database* db, LogService* log)
      : db_(db), log_(log), activities_(db), registrations_(db), tickets_(db) {}

  bool Signup(const Session& actor, std::int64_t activity_id, Registration* out,
              std::string* error);
  bool Cancel(const Session& actor, std::int64_t registration_id,
              std::string* error);
  bool ConfirmWaiting(const Session& actor, std::int64_t registration_id,
                      std::string* error);
  int ExpireConfirmations();
  int MarkAbsent(std::int64_t activity_id);
  std::vector<Registration> MyRegistrations(const Session& actor);
  bool FindTicket(std::int64_t registration_id, TicketCode* out);
  // 候补确认时限，单位秒；实验一规定为限时确认。
  static constexpr std::int64_t kConfirmWindowSeconds = 30 * 60;

 private:
  bool PromoteNext(std::int64_t activity_id);
  bool IssueTicket(const Registration& registration, TicketCode* out);
  Database* db_;
  LogService* log_;
  ActivityDao activities_;
  RegistrationDao registrations_;
  TicketDao tickets_;
};

// 签到验票模块（REQ-016）。
class CheckinService {
 public:
  CheckinService(Database* db, LogService* log)
      : log_(log), registrations_(db), tickets_(db) {}

  struct Result {
    bool ok = false;
    bool duplicate = false;
    std::string message;
    Registration registration;
  };

  Result Verify(const Session& actor, const std::string& code);

 private:
  LogService* log_;
  RegistrationDao registrations_;
  TicketDao tickets_;
};

// 黑名单与统计模块（REQ-018 ~ REQ-020）。
class StatsService {
 public:
  StatsService(Database* db, LogService* log)
      : log_(log), users_(db), registrations_(db), activities_(db) {}

  struct ActivityStats {
    int capacity = 0;
    int confirmed = 0;
    int checked_in = 0;
    int absent = 0;
    int waiting = 0;
    double signup_rate = 0.0;
  };

  struct Overview {
    int total_registrations = 0;
    double average_checkin_rate = 0.0;
    int blacklisted = 0;
    int published_this_month = 0;
  };

  bool Compute(std::int64_t activity_id, ActivityStats* out);
  Overview Summarize();
  std::vector<User> Blacklist();
  bool Release(std::int64_t user_id, std::string* error);
  bool ExportRoster(const Session& actor, std::int64_t activity_id,
                    const std::string& path, std::string* error);

 private:
  LogService* log_;
  UserDao users_;
  RegistrationDao registrations_;
  ActivityDao activities_;
};

}  // namespace ticket

#endif  // CODE_SRC_SERVICES_H_
