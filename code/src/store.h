// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 数据访问层：SQLite 连接封装与各实体 DAO。
// 对应实验二包图中的 DAO 包；上层业务模块只依赖这里的接口。

#ifndef CODE_SRC_STORE_H_
#define CODE_SRC_STORE_H_

#include <cstdint>
#include <string>
#include <vector>

#include "src/domain.h"

struct sqlite3;
struct sqlite3_stmt;

namespace ticket {

// SQLite 连接的 RAII 包装。
class Database {
 public:
  Database() = default;
  ~Database();

  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;

  bool Open(const std::string& path, std::string* error);
  bool Exec(const std::string& sql, std::string* error);

 private:
  sqlite3* db_ = nullptr;
  friend class Statement;
};

// 预处理语句：负责参数绑定与结果读取，析构时自动 finalize。
class Statement {
 public:
  Statement(Database* db, const std::string& sql);
  ~Statement();

  Statement(const Statement&) = delete;
  Statement& operator=(const Statement&) = delete;

  bool ok() const { return stmt_ != nullptr; }
  void BindInt(int index, std::int64_t value);
  void BindText(int index, const std::string& value);
  bool Step();  // true 表示本行有数据
  std::int64_t LastInsertId() const;

  std::int64_t ColumnInt(int column) const;
  std::string ColumnText(int column) const;

 private:
  sqlite3_stmt* stmt_ = nullptr;
};

// 建表与初始配置。
bool InitSchema(Database* db, std::string* error);

class UserDao {
 public:
  explicit UserDao(Database* db) : db_(db) {}

  bool Create(const User& user, std::int64_t* id);
  bool FindByStudentNo(const std::string& student_no, User* out);
  bool FindById(std::int64_t id, User* out);
  bool UpdateAbsence(std::int64_t user_id, int absence_count, bool blacklisted);
  bool SetBlacklisted(std::int64_t user_id, bool blacklisted);
  std::vector<User> ListBlacklisted();
  std::vector<User> ListAll();

 private:
  Database* db_;
};

class ActivityDao {
 public:
  explicit ActivityDao(Database* db) : db_(db) {}

  bool Create(Activity* activity);
  bool Update(const Activity& activity);
  bool UpdateStatus(std::int64_t id, ActivityStatus status);
  bool FindById(std::int64_t id, Activity* out);
  std::vector<Activity> ListByPublisher(std::int64_t publisher_id);
  std::vector<Activity> Search(const ActivityQuery& query);
  std::vector<Activity> ListPending();

 private:
  Database* db_;
};

class RegistrationDao {
 public:
  explicit RegistrationDao(Database* db) : db_(db) {}

  bool Create(Registration* registration);
  bool Update(const Registration& registration);
  bool FindById(std::int64_t id, Registration* out);
  bool FindByUserAndActivity(std::int64_t user_id, std::int64_t activity_id,
                             Registration* out);
  std::vector<Registration> ListByUser(std::int64_t user_id);
  std::vector<Registration> ListByActivity(std::int64_t activity_id);
  std::vector<Registration> ListWaiting(std::int64_t activity_id);
  std::vector<Registration> ListExpired(Timestamp now);
  int CountByStatus(std::int64_t activity_id, RegistrationStatus status);
  int CountConfirmedByTag(std::int64_t activity_id, MemberTag tag);
  std::int64_t TotalConfirmedInRange(Timestamp from, Timestamp to);
  int NextQueueNumber(std::int64_t activity_id);

 private:
  Database* db_;
};

class TicketDao {
 public:
  explicit TicketDao(Database* db) : db_(db) {}

  bool Create(TicketCode* ticket);
  bool FindByCode(const std::string& code, TicketCode* out);
  bool FindByRegistration(std::int64_t registration_id, TicketCode* out);
  bool MarkUsed(std::int64_t id);

 private:
  Database* db_;
};

class LogDao {
 public:
  explicit LogDao(Database* db) : db_(db) {}

  bool Add(OperationLog* log);
  std::vector<OperationLog> Query(std::int64_t user_id_or_zero,
                                  const std::string& action, Timestamp from,
                                  Timestamp to);

 private:
  Database* db_;
};

}  // namespace ticket

#endif  // CODE_SRC_STORE_H_
