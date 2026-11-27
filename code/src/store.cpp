// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// SQLite 连接、预处理语句与五个 DAO 的实现。

#include "src/store.h"

#include <sqlite3.h>

#include <cstdint>
#include <string>
#include <vector>

namespace ticket {
namespace {

std::string LastError(sqlite3* db) {
  const char* text = db == nullptr ? "database is null" : sqlite3_errmsg(db);
  return text == nullptr ? "unknown error" : text;
}

std::string UserColumns() {
  return "id, student_no, name_cipher, password_hash, salt, role, "
         "member_tag, absence_count, blacklisted";
}

std::string ActivityColumns() {
  return "id, publisher_id, title, description, location, start_time, "
         "signup_deadline, price_cents, quota_club, quota_external, status";
}

std::string RegistrationColumns() {
  return "id, user_id, activity_id, status, joined_at, confirm_deadline, "
         "queue_no";
}

bool ReadUser(Statement* st, User* out) {
  Role role = Role::kParticipant;
  MemberTag tag = MemberTag::kExternal;
  ParseRole(st->ColumnText(5), &role);
  ParseMemberTag(st->ColumnText(6), &tag);
  out->id = st->ColumnInt(0);
  out->student_no = st->ColumnText(1);
  out->name_cipher = st->ColumnText(2);
  out->password_hash = st->ColumnText(3);
  out->salt = st->ColumnText(4);
  out->role = role;
  out->tag = tag;
  out->absence_count = static_cast<int>(st->ColumnInt(7));
  out->blacklisted = st->ColumnInt(8) != 0;
  return true;
}

bool ReadActivity(Statement* st, Activity* out) {
  ActivityStatus status = ActivityStatus::kDraft;
  ParseActivityStatus(st->ColumnText(10), &status);
  out->id = st->ColumnInt(0);
  out->publisher_id = st->ColumnInt(1);
  out->title = st->ColumnText(2);
  out->description = st->ColumnText(3);
  out->location = st->ColumnText(4);
  out->start_time = st->ColumnInt(5);
  out->signup_deadline = st->ColumnInt(6);
  out->price_cents = st->ColumnInt(7);
  out->quota_club = static_cast<int>(st->ColumnInt(8));
  out->quota_external = static_cast<int>(st->ColumnInt(9));
  out->status = status;
  return true;
}

bool ReadRegistration(Statement* st, Registration* out) {
  RegistrationStatus status = RegistrationStatus::kWaiting;
  ParseRegistrationStatus(st->ColumnText(3), &status);
  out->id = st->ColumnInt(0);
  out->user_id = st->ColumnInt(1);
  out->activity_id = st->ColumnInt(2);
  out->status = status;
  out->joined_at = st->ColumnInt(4);
  out->confirm_deadline = st->ColumnInt(5);
  out->queue_no = static_cast<int>(st->ColumnInt(6));
  return true;
}

}  // namespace

Database::~Database() {
  if (db_ != nullptr) sqlite3_close(db_);
}

bool Database::Open(const std::string& path, std::string* error) {
  if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
    *error = LastError(db_);
    return false;
  }
  sqlite3_busy_timeout(db_, 3000);
  Exec("PRAGMA foreign_keys = ON;", error);
  return true;
}

bool Database::Exec(const std::string& sql, std::string* error) {
  char* message = nullptr;
  if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &message) != SQLITE_OK) {
    *error = message == nullptr ? "exec failed" : message;
    sqlite3_free(message);
    return false;
  }
  return true;
}

Statement::Statement(Database* db, const std::string& sql) {
  if (db == nullptr || db->db_ == nullptr) return;
  if (sqlite3_prepare_v2(db->db_, sql.c_str(), -1, &stmt_, nullptr) !=
      SQLITE_OK) {
    stmt_ = nullptr;
  }
}

Statement::~Statement() {
  if (stmt_ != nullptr) sqlite3_finalize(stmt_);
}

void Statement::BindInt(int index, std::int64_t value) {
  if (stmt_ == nullptr) return;
  sqlite3_bind_int64(stmt_, index, value);
}

void Statement::BindText(int index, const std::string& value) {
  if (stmt_ == nullptr) return;
  sqlite3_bind_text(stmt_, index, value.c_str(), -1, SQLITE_TRANSIENT);
}

bool Statement::Step() {
  if (stmt_ == nullptr) return false;
  const int code = sqlite3_step(stmt_);
  return code == SQLITE_ROW;
}

std::int64_t Statement::LastInsertId() const {
  if (stmt_ == nullptr) return 0;
  return sqlite3_last_insert_rowid(sqlite3_db_handle(stmt_));
}

std::int64_t Statement::ColumnInt(int column) const {
  if (stmt_ == nullptr) return 0;
  return sqlite3_column_int64(stmt_, column);
}

std::string Statement::ColumnText(int column) const {
  if (stmt_ == nullptr) return std::string();
  const unsigned char* text = sqlite3_column_text(stmt_, column);
  if (text == nullptr) return std::string();
  return std::string(reinterpret_cast<const char*>(text));
}

bool InitSchema(Database* db, std::string* error) {
  const char* statements[] = {
      "CREATE TABLE IF NOT EXISTS users ("
      " id INTEGER PRIMARY KEY AUTOINCREMENT,"
      " student_no TEXT NOT NULL UNIQUE,"
      " name_cipher TEXT NOT NULL,"
      " password_hash TEXT NOT NULL,"
      " salt TEXT NOT NULL,"
      " role TEXT NOT NULL,"
      " member_tag TEXT NOT NULL,"
      " absence_count INTEGER NOT NULL DEFAULT 0,"
      " blacklisted INTEGER NOT NULL DEFAULT 0);",
      "CREATE TABLE IF NOT EXISTS activities ("
      " id INTEGER PRIMARY KEY AUTOINCREMENT,"
      " publisher_id INTEGER NOT NULL,"
      " title TEXT NOT NULL,"
      " description TEXT NOT NULL DEFAULT '',"
      " location TEXT NOT NULL,"
      " start_time INTEGER NOT NULL,"
      " signup_deadline INTEGER NOT NULL,"
      " price_cents INTEGER NOT NULL DEFAULT 0,"
      " quota_club INTEGER NOT NULL,"
      " quota_external INTEGER NOT NULL,"
      " status TEXT NOT NULL);",
      "CREATE TABLE IF NOT EXISTS registrations ("
      " id INTEGER PRIMARY KEY AUTOINCREMENT,"
      " user_id INTEGER NOT NULL,"
      " activity_id INTEGER NOT NULL,"
      " status TEXT NOT NULL,"
      " joined_at INTEGER NOT NULL,"
      " confirm_deadline INTEGER NOT NULL DEFAULT 0,"
      " queue_no INTEGER NOT NULL DEFAULT 0,"
      " UNIQUE(user_id, activity_id));",
      "CREATE TABLE IF NOT EXISTS ticket_codes ("
      " id INTEGER PRIMARY KEY AUTOINCREMENT,"
      " registration_id INTEGER NOT NULL UNIQUE,"
      " code TEXT NOT NULL UNIQUE,"
      " used INTEGER NOT NULL DEFAULT 0,"
      " created_at INTEGER NOT NULL);",
      "CREATE TABLE IF NOT EXISTS operation_logs ("
      " id INTEGER PRIMARY KEY AUTOINCREMENT,"
      " user_id INTEGER NOT NULL,"
      " action TEXT NOT NULL,"
      " target_type TEXT NOT NULL,"
      " target_id INTEGER NOT NULL,"
      " created_at INTEGER NOT NULL);",
      "CREATE INDEX IF NOT EXISTS idx_reg_activity"
      " ON registrations(activity_id, status);",
      "CREATE INDEX IF NOT EXISTS idx_log_user"
      " ON operation_logs(user_id, created_at);",
  };
  for (const char* sql : statements) {
    if (!db->Exec(sql, error)) return false;
  }
  return true;
}

bool UserDao::Create(const User& user, std::int64_t* id) {
  Statement st(db_,
               "INSERT INTO users (student_no, name_cipher, password_hash, "
               "salt, role, member_tag, absence_count, blacklisted) "
               "VALUES (?, ?, ?, ?, ?, ?, ?, ?);");
  st.BindText(1, user.student_no);
  st.BindText(2, user.name_cipher);
  st.BindText(3, user.password_hash);
  st.BindText(4, user.salt);
  st.BindText(5, ToString(user.role));
  st.BindText(6, ToString(user.tag));
  st.BindInt(7, user.absence_count);
  st.BindInt(8, user.blacklisted ? 1 : 0);
  if (st.Step()) return false;
  *id = st.LastInsertId();
  return true;
}

bool UserDao::FindByStudentNo(const std::string& student_no, User* out) {
  Statement st(db_, std::string("SELECT ") + UserColumns() +
                        " FROM users WHERE student_no = ?;");
  st.BindText(1, student_no);
  if (!st.Step()) return false;
  return ReadUser(&st, out);
}

bool UserDao::FindById(std::int64_t id, User* out) {
  Statement st(db_, std::string("SELECT ") + UserColumns() +
                        " FROM users WHERE id = ?;");
  st.BindInt(1, id);
  if (!st.Step()) return false;
  return ReadUser(&st, out);
}

bool UserDao::UpdateAbsence(std::int64_t user_id, int absence_count,
                            bool blacklisted) {
  Statement st(db_,
               "UPDATE users SET absence_count = ?, blacklisted = ? "
               "WHERE id = ?;");
  st.BindInt(1, absence_count);
  st.BindInt(2, blacklisted ? 1 : 0);
  st.BindInt(3, user_id);
  return !st.Step();
}

bool UserDao::SetBlacklisted(std::int64_t user_id, bool blacklisted) {
  Statement st(db_, "UPDATE users SET blacklisted = ? WHERE id = ?;");
  st.BindInt(1, blacklisted ? 1 : 0);
  st.BindInt(2, user_id);
  return !st.Step();
}

std::vector<User> UserDao::ListBlacklisted() {
  std::vector<User> result;
  Statement st(db_, std::string("SELECT ") + UserColumns() +
                        " FROM users WHERE blacklisted = 1 "
                        "ORDER BY absence_count DESC, id ASC;");
  while (st.Step()) {
    User user;
    ReadUser(&st, &user);
    result.push_back(user);
  }
  return result;
}

std::vector<User> UserDao::ListAll() {
  std::vector<User> result;
  Statement st(db_, std::string("SELECT ") + UserColumns() +
                        " FROM users ORDER BY id ASC;");
  while (st.Step()) {
    User user;
    ReadUser(&st, &user);
    result.push_back(user);
  }
  return result;
}

bool ActivityDao::Create(Activity* activity) {
  Statement st(db_,
               "INSERT INTO activities (publisher_id, title, description, "
               "location, start_time, signup_deadline, price_cents, "
               "quota_club, quota_external, status) "
               "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
  st.BindInt(1, activity->publisher_id);
  st.BindText(2, activity->title);
  st.BindText(3, activity->description);
  st.BindText(4, activity->location);
  st.BindInt(5, activity->start_time);
  st.BindInt(6, activity->signup_deadline);
  st.BindInt(7, activity->price_cents);
  st.BindInt(8, activity->quota_club);
  st.BindInt(9, activity->quota_external);
  st.BindText(10, ToString(activity->status));
  if (st.Step()) return false;
  activity->id = st.LastInsertId();
  return true;
}

bool ActivityDao::Update(const Activity& activity) {
  Statement st(db_,
               "UPDATE activities SET title = ?, description = ?, "
               "location = ?, start_time = ?, signup_deadline = ?, "
               "price_cents = ?, quota_club = ?, quota_external = ?, "
               "status = ? WHERE id = ?;");
  st.BindText(1, activity.title);
  st.BindText(2, activity.description);
  st.BindText(3, activity.location);
  st.BindInt(4, activity.start_time);
  st.BindInt(5, activity.signup_deadline);
  st.BindInt(6, activity.price_cents);
  st.BindInt(7, activity.quota_club);
  st.BindInt(8, activity.quota_external);
  st.BindText(9, ToString(activity.status));
  st.BindInt(10, activity.id);
  return !st.Step();
}

bool ActivityDao::UpdateStatus(std::int64_t id, ActivityStatus status) {
  Statement st(db_, "UPDATE activities SET status = ? WHERE id = ?;");
  st.BindText(1, ToString(status));
  st.BindInt(2, id);
  return !st.Step();
}

bool ActivityDao::FindById(std::int64_t id, Activity* out) {
  Statement st(db_, std::string("SELECT ") + ActivityColumns() +
                        " FROM activities WHERE id = ?;");
  st.BindInt(1, id);
  if (!st.Step()) return false;
  return ReadActivity(&st, out);
}

std::vector<Activity> ActivityDao::ListByPublisher(std::int64_t publisher_id) {
  std::vector<Activity> result;
  Statement st(db_, std::string("SELECT ") + ActivityColumns() +
                        " FROM activities WHERE publisher_id = ? "
                        "ORDER BY id DESC;");
  st.BindInt(1, publisher_id);
  while (st.Step()) {
    Activity activity;
    ReadActivity(&st, &activity);
    result.push_back(activity);
  }
  return result;
}

std::vector<Activity> ActivityDao::Search(const ActivityQuery& query) {
  std::vector<Activity> result;
  std::string sql = std::string("SELECT ") + ActivityColumns() +
                    " FROM activities WHERE 1 = 1";
  if (query.has_status) sql += " AND status = ?";
  if (!query.keyword.empty()) {
    sql += " AND (title LIKE ? OR location LIKE ?)";
  }
  if (query.has_from) sql += " AND start_time >= ?";
  if (query.has_to) sql += " AND start_time <= ?";
  sql += " ORDER BY start_time ASC;";
  Statement st(db_, sql);
  int index = 1;
  if (query.has_status) {
    st.BindText(index++, ToString(query.status));
  }
  if (!query.keyword.empty()) {
    const std::string pattern = "%" + query.keyword + "%";
    st.BindText(index++, pattern);
    st.BindText(index++, pattern);
  }
  if (query.has_from) st.BindInt(index++, query.from);
  if (query.has_to) st.BindInt(index++, query.to);
  while (st.Step()) {
    Activity activity;
    ReadActivity(&st, &activity);
    result.push_back(activity);
  }
  return result;
}

std::vector<Activity> ActivityDao::ListPending() {
  std::vector<Activity> result;
  Statement st(db_, std::string("SELECT ") + ActivityColumns() +
                        " FROM activities WHERE status = 'PENDING' "
                        "ORDER BY id ASC;");
  while (st.Step()) {
    Activity activity;
    ReadActivity(&st, &activity);
    result.push_back(activity);
  }
  return result;
}

bool RegistrationDao::Create(Registration* registration) {
  Statement st(db_,
               "INSERT INTO registrations (user_id, activity_id, status, "
               "joined_at, confirm_deadline, queue_no) "
               "VALUES (?, ?, ?, ?, ?, ?);");
  st.BindInt(1, registration->user_id);
  st.BindInt(2, registration->activity_id);
  st.BindText(3, ToString(registration->status));
  st.BindInt(4, registration->joined_at);
  st.BindInt(5, registration->confirm_deadline);
  st.BindInt(6, registration->queue_no);
  if (st.Step()) return false;
  registration->id = st.LastInsertId();
  return true;
}

bool RegistrationDao::Update(const Registration& registration) {
  Statement st(db_,
               "UPDATE registrations SET status = ?, confirm_deadline = ?, "
               "queue_no = ? WHERE id = ?;");
  st.BindText(1, ToString(registration.status));
  st.BindInt(2, registration.confirm_deadline);
  st.BindInt(3, registration.queue_no);
  st.BindInt(4, registration.id);
  return !st.Step();
}

bool RegistrationDao::FindById(std::int64_t id, Registration* out) {
  Statement st(db_, std::string("SELECT ") + RegistrationColumns() +
                        " FROM registrations WHERE id = ?;");
  st.BindInt(1, id);
  if (!st.Step()) return false;
  return ReadRegistration(&st, out);
}

bool RegistrationDao::FindByUserAndActivity(std::int64_t user_id,
                                            std::int64_t activity_id,
                                            Registration* out) {
  Statement st(db_, std::string("SELECT ") + RegistrationColumns() +
                        " FROM registrations WHERE user_id = ? AND "
                        "activity_id = ?;");
  st.BindInt(1, user_id);
  st.BindInt(2, activity_id);
  if (!st.Step()) return false;
  return ReadRegistration(&st, out);
}

std::vector<Registration> RegistrationDao::ListByUser(std::int64_t user_id) {
  std::vector<Registration> result;
  Statement st(db_, std::string("SELECT ") + RegistrationColumns() +
                        " FROM registrations WHERE user_id = ? "
                        "ORDER BY joined_at DESC;");
  st.BindInt(1, user_id);
  while (st.Step()) {
    Registration item;
    ReadRegistration(&st, &item);
    result.push_back(item);
  }
  return result;
}

std::vector<Registration> RegistrationDao::ListByActivity(
    std::int64_t activity_id) {
  std::vector<Registration> result;
  Statement st(db_, std::string("SELECT ") + RegistrationColumns() +
                        " FROM registrations WHERE activity_id = ? "
                        "ORDER BY joined_at ASC;");
  st.BindInt(1, activity_id);
  while (st.Step()) {
    Registration item;
    ReadRegistration(&st, &item);
    result.push_back(item);
  }
  return result;
}

std::vector<Registration> RegistrationDao::ListWaiting(
    std::int64_t activity_id) {
  std::vector<Registration> result;
  Statement st(db_, std::string("SELECT ") + RegistrationColumns() +
                        " FROM registrations WHERE activity_id = ? AND "
                        "status = 'WAITING' ORDER BY queue_no ASC;");
  st.BindInt(1, activity_id);
  while (st.Step()) {
    Registration item;
    ReadRegistration(&st, &item);
    result.push_back(item);
  }
  return result;
}

std::vector<Registration> RegistrationDao::ListExpired(Timestamp now) {
  std::vector<Registration> result;
  Statement st(db_, std::string("SELECT ") + RegistrationColumns() +
                        " FROM registrations WHERE status = 'CONFIRMED' AND "
                        "confirm_deadline > 0 AND confirm_deadline < ? "
                        "ORDER BY confirm_deadline ASC;");
  st.BindInt(1, now);
  while (st.Step()) {
    Registration item;
    ReadRegistration(&st, &item);
    result.push_back(item);
  }
  return result;
}

int RegistrationDao::CountByStatus(std::int64_t activity_id,
                                   RegistrationStatus status) {
  Statement st(db_,
               "SELECT COUNT(*) FROM registrations WHERE activity_id = ? "
               "AND status = ?;");
  st.BindInt(1, activity_id);
  st.BindText(2, ToString(status));
  if (!st.Step()) return 0;
  return static_cast<int>(st.ColumnInt(0));
}

int RegistrationDao::CountConfirmedByTag(std::int64_t activity_id,
                                         MemberTag tag) {
  Statement st(db_,
               "SELECT COUNT(*) FROM registrations r "
               "JOIN users u ON u.id = r.user_id "
               "WHERE r.activity_id = ? AND u.member_tag = ? AND "
               "r.status IN ('CONFIRMED', 'CHECKED_IN');");
  st.BindInt(1, activity_id);
  st.BindText(2, ToString(tag));
  if (!st.Step()) return 0;
  return static_cast<int>(st.ColumnInt(0));
}

std::int64_t RegistrationDao::TotalConfirmedInRange(Timestamp from,
                                                    Timestamp to) {
  Statement st(db_,
               "SELECT COUNT(*) FROM registrations WHERE "
               "status IN ('CONFIRMED', 'CHECKED_IN') AND joined_at >= ? "
               "AND joined_at <= ?;");
  st.BindInt(1, from);
  st.BindInt(2, to);
  if (!st.Step()) return 0;
  return st.ColumnInt(0);
}

int RegistrationDao::NextQueueNumber(std::int64_t activity_id) {
  Statement st(db_,
               "SELECT COALESCE(MAX(queue_no), 0) FROM registrations "
               "WHERE activity_id = ?;");
  st.BindInt(1, activity_id);
  if (!st.Step()) return 1;
  return static_cast<int>(st.ColumnInt(0)) + 1;
}

bool TicketDao::Create(TicketCode* ticket) {
  Statement st(db_,
               "INSERT INTO ticket_codes (registration_id, code, used, "
               "created_at) VALUES (?, ?, ?, ?);");
  st.BindInt(1, ticket->registration_id);
  st.BindText(2, ticket->code);
  st.BindInt(3, ticket->used ? 1 : 0);
  st.BindInt(4, ticket->created_at);
  if (st.Step()) return false;
  ticket->id = st.LastInsertId();
  return true;
}

bool TicketDao::FindByCode(const std::string& code, TicketCode* out) {
  Statement st(db_,
               "SELECT id, registration_id, code, used, created_at "
               "FROM ticket_codes WHERE code = ?;");
  st.BindText(1, code);
  if (!st.Step()) return false;
  out->id = st.ColumnInt(0);
  out->registration_id = st.ColumnInt(1);
  out->code = st.ColumnText(2);
  out->used = st.ColumnInt(3) != 0;
  out->created_at = st.ColumnInt(4);
  return true;
}

bool TicketDao::FindByRegistration(std::int64_t registration_id,
                                   TicketCode* out) {
  Statement st(db_,
               "SELECT id, registration_id, code, used, created_at "
               "FROM ticket_codes WHERE registration_id = ?;");
  st.BindInt(1, registration_id);
  if (!st.Step()) return false;
  out->id = st.ColumnInt(0);
  out->registration_id = st.ColumnInt(1);
  out->code = st.ColumnText(2);
  out->used = st.ColumnInt(3) != 0;
  out->created_at = st.ColumnInt(4);
  return true;
}

bool TicketDao::MarkUsed(std::int64_t id) {
  Statement st(db_, "UPDATE ticket_codes SET used = 1 WHERE id = ?;");
  st.BindInt(1, id);
  return !st.Step();
}

bool LogDao::Add(OperationLog* log) {
  Statement st(db_,
               "INSERT INTO operation_logs (user_id, action, target_type, "
               "target_id, created_at) VALUES (?, ?, ?, ?, ?);");
  st.BindInt(1, log->user_id);
  st.BindText(2, log->action);
  st.BindText(3, log->target_type);
  st.BindInt(4, log->target_id);
  st.BindInt(5, log->created_at);
  return !st.Step();
}

std::vector<OperationLog> LogDao::Query(std::int64_t user_id_or_zero,
                                        const std::string& action,
                                        Timestamp from, Timestamp to) {
  std::vector<OperationLog> result;
  std::string sql =
      "SELECT id, user_id, action, target_type, target_id, created_at "
      "FROM operation_logs WHERE created_at >= ? AND created_at <= ?";
  if (user_id_or_zero > 0) sql += " AND user_id = ?";
  if (!action.empty()) sql += " AND action = ?";
  sql += " ORDER BY id DESC LIMIT 200;";
  Statement st(db_, sql);
  int index = 1;
  st.BindInt(index++, from);
  st.BindInt(index++, to);
  if (user_id_or_zero > 0) st.BindInt(index++, user_id_or_zero);
  if (!action.empty()) st.BindText(index++, action);
  while (st.Step()) {
    OperationLog log;
    log.id = st.ColumnInt(0);
    log.user_id = st.ColumnInt(1);
    log.action = st.ColumnText(2);
    log.target_type = st.ColumnText(3);
    log.target_id = st.ColumnInt(4);
    log.created_at = st.ColumnInt(5);
    result.push_back(log);
  }
  return result;
}

}  // namespace ticket
