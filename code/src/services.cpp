// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 业务逻辑层实现：权限矩阵、报名与候补、签到、统计与日志。

#include "src/services.h"

#include <ctime>
#include <fstream>
#include <string>
#include <vector>

#include "src/crypto.h"

namespace ticket {
namespace {

bool CheckPermission(const Session& actor, const std::string& action,
                     std::string* error) {
  if (!actor.valid) {
    *error = "请先登录";
    return false;
  }
  if (!AuthService::Permits(actor.role, action)) {
    *error = "当前角色无权执行该操作";
    return false;
  }
  return true;
}

std::string DecryptedName(const User& user) {
  std::string plain;
  if (!DecryptName(user.name_cipher, NameKey(), &plain)) return "**";
  return plain;
}

// 把字段转成 CSV 安全形式：以 = + - @ 开头的文本加单引号前缀，
// 防止表格软件把它当公式执行；含逗号、引号、换行时用双引号包裹。
std::string CsvField(const std::string& value) {
  std::string field = value;
  if (!field.empty()) {
    const char lead = field[0];
    if (lead == '=' || lead == '+' || lead == '-' || lead == '@' ||
        lead == '\t' || lead == '\r') {
      field.insert(field.begin(), '\'');
    }
  }
  if (field.find_first_of(",\"\n\r") != std::string::npos) {
    std::string quoted = "\"";
    for (char ch : field) {
      if (ch == '"') quoted += '"';
      quoted += ch;
    }
    quoted += '"';
    return quoted;
  }
  return field;
}

}  // namespace

void LogService::Write(std::int64_t user_id, const std::string& action,
                       const std::string& target_type, std::int64_t target_id) {
  OperationLog log;
  log.user_id = user_id;
  log.action = action;
  log.target_type = target_type;
  log.target_id = target_id;
  log.created_at = Now();
  dao_.Add(&log);
}

std::vector<OperationLog> LogService::Query(std::int64_t user_id,
                                            const std::string& action,
                                            Timestamp from, Timestamp to) {
  return dao_.Query(user_id, action, from, to);
}

bool AuthService::Permits(Role role, const std::string& action) {
  if (action == "activity.create") {
    return role == Role::kPublisher || role == Role::kAdmin;
  }
  if (action == "activity.review" || action == "activity.update" ||
      action == "activity.cancel") {
    return role == Role::kAdmin;
  }
  if (action == "signup") {
    return role == Role::kParticipant || role == Role::kAdmin;
  }
  if (action == "checkin") {
    return role == Role::kChecker || role == Role::kAdmin;
  }
  if (action == "stats" || action == "log" || action == "blacklist") {
    return role == Role::kAdmin;
  }
  return false;
}

bool AuthService::Register(const std::string& student_no,
                           const std::string& password, const std::string& name,
                           Role role, MemberTag tag, Session* session,
                           std::string* error) {
  if (student_no.size() < 6) {
    *error = "学号长度不足";
    return false;
  }
  if (password.size() < 6) {
    *error = "密码至少 6 位";
    return false;
  }
  if (name.empty()) {
    *error = "姓名不能为空";
    return false;
  }
  UserDao users(db_);
  User existing;
  if (users.FindByStudentNo(student_no, &existing)) {
    *error = "该学号已注册";
    return false;
  }
  User user;
  user.student_no = student_no;
  user.name = name;
  user.salt = MakeSalt();
  user.password_hash = HashPassword(password, user.salt);
  user.name_cipher = EncryptName(name, NameKey());
  user.role = role;
  user.tag = tag;
  std::int64_t id = 0;
  if (!users.Create(user, &id)) {
    *error = "写入用户失败";
    return false;
  }
  log_->Write(id, "register", "user", id);
  session->valid = true;
  session->user_id = id;
  session->student_no = student_no;
  session->name = name;
  session->role = role;
  session->tag = tag;
  return true;
}

bool AuthService::Login(const std::string& student_no,
                        const std::string& password, Session* session,
                        std::string* error) {
  UserDao users(db_);
  User user;
  if (!users.FindByStudentNo(student_no, &user)) {
    *error = "学号不存在";
    return false;
  }
  if (HashPassword(password, user.salt) != user.password_hash) {
    *error = "密码错误";
    return false;
  }
  if (!Reload(user.id, session, error)) return false;
  log_->Write(user.id, "login", "user", user.id);
  return true;
}

bool AuthService::Reload(std::int64_t user_id, Session* session,
                         std::string* error) {
  UserDao users(db_);
  User user;
  if (!users.FindById(user_id, &user)) {
    *error = "用户不存在";
    return false;
  }
  session->valid = true;
  session->user_id = user.id;
  session->student_no = user.student_no;
  session->name = DecryptedName(user);
  session->role = user.role;
  session->tag = user.tag;
  return true;
}

bool ActivityService::Create(const Session& actor, Activity* activity,
                             std::string* error) {
  if (!CheckPermission(actor, "activity.create", error)) return false;
  if (activity->title.empty() || activity->location.empty()) {
    *error = "活动名称与地点不能为空";
    return false;
  }
  if (activity->quota_club <= 0 || activity->quota_external <= 0) {
    *error = "名额必须为正数";
    return false;
  }
  if (activity->signup_deadline <= 0 ||
      activity->signup_deadline > activity->start_time) {
    *error = "报名截止时间必须早于活动开始时间";
    return false;
  }
  activity->publisher_id = actor.user_id;
  if (activity->status != ActivityStatus::kDraft &&
      activity->status != ActivityStatus::kPending) {
    activity->status = ActivityStatus::kDraft;
  }
  if (!dao_.Create(activity)) {
    *error = "保存活动失败";
    return false;
  }
  log_->Write(actor.user_id, "activity.create", "activity", activity->id);
  return true;
}

bool ActivityService::SubmitForReview(const Session& actor,
                                      std::int64_t activity_id,
                                      std::string* error) {
  if (!CheckPermission(actor, "activity.create", error)) return false;
  Activity activity;
  if (!dao_.FindById(activity_id, &activity)) {
    *error = "活动不存在";
    return false;
  }
  if (activity.publisher_id != actor.user_id && actor.role != Role::kAdmin) {
    *error = "只能提交自己创建的活动";
    return false;
  }
  if (activity.status != ActivityStatus::kDraft) {
    *error = "只有草稿状态可以提交审核";
    return false;
  }
  if (!dao_.UpdateStatus(activity_id, ActivityStatus::kPending)) {
    *error = "更新状态失败";
    return false;
  }
  log_->Write(actor.user_id, "activity.submit", "activity", activity_id);
  return true;
}

bool ActivityService::Approve(const Session& actor, std::int64_t activity_id,
                              std::string* error) {
  if (!CheckPermission(actor, "activity.review", error)) return false;
  Activity activity;
  if (!dao_.FindById(activity_id, &activity)) {
    *error = "活动不存在";
    return false;
  }
  if (activity.status != ActivityStatus::kPending) {
    *error = "只有待审核活动可以发布";
    return false;
  }
  if (!dao_.UpdateStatus(activity_id, ActivityStatus::kPublished)) {
    *error = "发布失败";
    return false;
  }
  log_->Write(actor.user_id, "activity.approve", "activity", activity_id);
  return true;
}

bool ActivityService::UpdateSchedule(const Session& actor,
                                     const Activity& activity,
                                     std::string* error) {
  if (!CheckPermission(actor, "activity.update", error)) return false;
  Activity stored;
  if (!dao_.FindById(activity.id, &stored)) {
    *error = "活动不存在";
    return false;
  }
  if (stored.status == ActivityStatus::kCancelled ||
      stored.status == ActivityStatus::kFinished) {
    *error = "该状态的活动不可修改";
    return false;
  }
  if (!dao_.Update(activity)) {
    *error = "更新失败";
    return false;
  }
  log_->Write(actor.user_id, "activity.update", "activity", activity.id);
  return true;
}

bool ActivityService::Cancel(const Session& actor, std::int64_t activity_id,
                             std::string* error) {
  if (!CheckPermission(actor, "activity.cancel", error)) return false;
  Activity activity;
  if (!dao_.FindById(activity_id, &activity)) {
    *error = "活动不存在";
    return false;
  }
  if (activity.status == ActivityStatus::kCancelled) {
    *error = "活动已取消";
    return false;
  }
  if (!dao_.UpdateStatus(activity_id, ActivityStatus::kCancelled)) {
    *error = "取消失败";
    return false;
  }
  log_->Write(actor.user_id, "activity.cancel", "activity", activity_id);
  return true;
}

std::vector<Activity> ActivityService::ListOwn(const Session& actor) {
  return dao_.ListByPublisher(actor.user_id);
}

std::vector<Activity> ActivityService::ListPending(const Session& actor) {
  if (actor.role != Role::kAdmin) return std::vector<Activity>();
  return dao_.ListPending();
}

int QueryService::Remaining(const Activity& activity, MemberTag tag) {
  const int limit =
      tag == MemberTag::kClub ? activity.quota_club : activity.quota_external;
  const int used = registrations_.CountConfirmedByTag(activity.id, tag);
  const int left = limit - used;
  return left > 0 ? left : 0;
}

int QueryService::TotalRemaining(const Activity& activity) {
  return Remaining(activity, MemberTag::kClub) +
         Remaining(activity, MemberTag::kExternal);
}

std::vector<Activity> QueryService::Search(const ActivityQuery& query) {
  return activities_.Search(query);
}

bool RegistrationService::IssueTicket(const Registration& registration,
                                      TicketCode* out) {
  TicketCode ticket;
  ticket.registration_id = registration.id;
  ticket.code = RandomTicketCode(10);
  ticket.used = false;
  ticket.created_at = Now();
  if (!tickets_.Create(&ticket)) return false;
  *out = ticket;
  return true;
}

bool RegistrationService::Signup(const Session& actor, std::int64_t activity_id,
                                 Registration* out, std::string* error) {
  if (!CheckPermission(actor, "signup", error)) return false;
  Activity activity;
  if (!activities_.FindById(activity_id, &activity)) {
    *error = "活动不存在";
    return false;
  }
  if (activity.status != ActivityStatus::kPublished) {
    *error = "活动未发布，暂不能报名";
    return false;
  }
  const Timestamp now = Now();
  if (activity.signup_deadline > 0 && now > activity.signup_deadline) {
    *error = "报名已截止";
    return false;
  }
  UserDao users(db_);
  User user;
  if (!users.FindById(actor.user_id, &user)) {
    *error = "用户不存在";
    return false;
  }
  if (user.blacklisted) {
    *error = "缺席次数过多，已被列入黑名单";
    return false;
  }
  Registration existing;
  if (registrations_.FindByUserAndActivity(actor.user_id, activity_id,
                                           &existing) &&
      existing.status != RegistrationStatus::kCancelled) {
    *error = "已提交过报名，请勿重复报名";
    return false;
  }
  Registration record;
  record.user_id = actor.user_id;
  record.activity_id = activity_id;
  record.joined_at = now;
  const int limit = user.tag == MemberTag::kClub ? activity.quota_club
                                                 : activity.quota_external;
  const int used = registrations_.CountConfirmedByTag(activity_id, user.tag);
  if (used < limit) {
    record.status = RegistrationStatus::kConfirmed;
    record.confirm_deadline = 0;
    record.queue_no = 0;
  } else {
    record.status = RegistrationStatus::kWaiting;
    record.queue_no = registrations_.NextQueueNumber(activity_id);
  }
  if (existing.id != 0) {
    record.id = existing.id;
    if (!registrations_.Update(record)) {
      *error = "恢复报名失败";
      return false;
    }
  } else if (!registrations_.Create(&record)) {
    *error = "创建报名记录失败";
    return false;
  }
  if (record.status == RegistrationStatus::kConfirmed) {
    TicketCode ticket;
    if (!IssueTicket(record, &ticket)) {
      *error = "生成验证码失败";
      return false;
    }
  }
  log_->Write(actor.user_id, "registration.signup", "registration", record.id);
  *out = record;
  return true;
}

bool RegistrationService::PromoteNext(std::int64_t activity_id) {
  std::vector<Registration> waiting = registrations_.ListWaiting(activity_id);
  if (waiting.empty()) return false;
  Registration next = waiting.front();
  if (!CanTransition(next.status, RegistrationStatus::kConfirmed)) {
    return false;
  }
  next.status = RegistrationStatus::kConfirmed;
  next.confirm_deadline = AddSeconds(Now(), kConfirmWindowSeconds);
  next.queue_no = 0;
  if (!registrations_.Update(next)) return false;
  TicketCode ticket;
  IssueTicket(next, &ticket);
  log_->Write(0, "registration.promote", "registration", next.id);
  return true;
}

bool RegistrationService::Cancel(const Session& actor,
                                 std::int64_t registration_id,
                                 std::string* error) {
  if (!actor.valid) {
    *error = "请先登录";
    return false;
  }
  Registration record;
  if (!registrations_.FindById(registration_id, &record)) {
    *error = "报名记录不存在";
    return false;
  }
  if (record.user_id != actor.user_id && actor.role != Role::kAdmin) {
    *error = "只能取消自己的报名";
    return false;
  }
  if (!CanTransition(record.status, RegistrationStatus::kCancelled)) {
    *error = "当前状态不可取消";
    return false;
  }
  const bool was_confirmed = record.status == RegistrationStatus::kConfirmed;
  record.status = RegistrationStatus::kCancelled;
  record.confirm_deadline = 0;
  record.queue_no = 0;
  if (!registrations_.Update(record)) {
    *error = "取消失败";
    return false;
  }
  if (was_confirmed) PromoteNext(record.activity_id);
  log_->Write(actor.user_id, "registration.cancel", "registration",
              registration_id);
  return true;
}

bool RegistrationService::ConfirmWaiting(const Session& actor,
                                         std::int64_t registration_id,
                                         std::string* error) {
  if (!actor.valid) {
    *error = "请先登录";
    return false;
  }
  Registration record;
  if (!registrations_.FindById(registration_id, &record)) {
    *error = "报名记录不存在";
    return false;
  }
  if (record.user_id != actor.user_id) {
    *error = "只能确认自己的候补";
    return false;
  }
  if (record.status != RegistrationStatus::kConfirmed) {
    *error = "当前没有待确认的候补名额";
    return false;
  }
  const Timestamp now = Now();
  if (record.confirm_deadline > 0 && now > record.confirm_deadline) {
    record.status = RegistrationStatus::kCancelled;
    record.confirm_deadline = 0;
    registrations_.Update(record);
    PromoteNext(record.activity_id);
    *error = "确认超时，名额已顺延";
    return false;
  }
  record.confirm_deadline = 0;
  if (!registrations_.Update(record)) {
    *error = "确认失败";
    return false;
  }
  log_->Write(actor.user_id, "registration.confirm", "registration",
              registration_id);
  return true;
}

int RegistrationService::ExpireConfirmations() {
  int expired = 0;
  std::vector<Registration> list = registrations_.ListExpired(Now());
  for (const auto& item : list) {
    Registration record = item;
    if (!CanTransition(record.status, RegistrationStatus::kCancelled)) {
      continue;
    }
    record.status = RegistrationStatus::kCancelled;
    record.confirm_deadline = 0;
    if (!registrations_.Update(record)) continue;
    PromoteNext(record.activity_id);
    log_->Write(0, "registration.expire", "registration", record.id);
    ++expired;
  }
  return expired;
}

int RegistrationService::MarkAbsent(std::int64_t activity_id) {
  int marked = 0;
  UserDao users(db_);
  std::vector<Registration> list = registrations_.ListByActivity(activity_id);
  for (const auto& item : list) {
    if (item.status != RegistrationStatus::kConfirmed) continue;
    if (!CanTransition(item.status, RegistrationStatus::kAbsent)) continue;
    Registration record = item;
    record.status = RegistrationStatus::kAbsent;
    if (!registrations_.Update(record)) continue;
    User user;
    if (users.FindById(record.user_id, &user)) {
      const int absences = user.absence_count + 1;
      users.UpdateAbsence(user.id, absences, absences >= 3);
    }
    ++marked;
  }
  if (marked > 0) {
    log_->Write(0, "registration.absent", "activity", activity_id);
  }
  return marked;
}

std::vector<Registration> RegistrationService::MyRegistrations(
    const Session& actor) {
  return registrations_.ListByUser(actor.user_id);
}

bool RegistrationService::FindTicket(std::int64_t registration_id,
                                     TicketCode* out) {
  return tickets_.FindByRegistration(registration_id, out);
}

CheckinService::Result CheckinService::Verify(const Session& actor,
                                              const std::string& code) {
  Result result;
  if (!AuthService::Permits(actor.role, "checkin")) {
    result.message = "当前角色无权验票";
    return result;
  }
  TicketCode ticket;
  if (!tickets_.FindByCode(code, &ticket)) {
    result.message = "验证码无效";
    return result;
  }
  Registration record;
  if (!registrations_.FindById(ticket.registration_id, &record)) {
    result.message = "报名记录不存在";
    return result;
  }
  result.registration = record;
  if (record.status == RegistrationStatus::kCheckedIn) {
    result.duplicate = true;
    result.ok = true;
    result.message = "该验证码已签到，未重复计数";
    return result;
  }
  if (!CanTransition(record.status, RegistrationStatus::kCheckedIn)) {
    result.message = "该报名当前状态不可签到";
    return result;
  }
  record.status = RegistrationStatus::kCheckedIn;
  if (!registrations_.Update(record)) {
    result.message = "更新签到状态失败";
    return result;
  }
  tickets_.MarkUsed(ticket.id);
  log_->Write(actor.user_id, "checkin.verify", "registration", record.id);
  result.ok = true;
  result.message = "签到成功";
  result.registration = record;
  return result;
}

bool StatsService::Compute(std::int64_t activity_id, ActivityStats* out) {
  Activity activity;
  if (!activities_.FindById(activity_id, &activity)) return false;
  out->capacity = activity.quota_club + activity.quota_external;
  out->confirmed =
      registrations_.CountByStatus(activity_id, RegistrationStatus::kConfirmed);
  out->checked_in =
      registrations_.CountByStatus(activity_id, RegistrationStatus::kCheckedIn);
  out->absent =
      registrations_.CountByStatus(activity_id, RegistrationStatus::kAbsent);
  out->waiting =
      registrations_.CountByStatus(activity_id, RegistrationStatus::kWaiting);
  const int expected = out->confirmed + out->checked_in + out->absent;
  out->signup_rate =
      expected == 0 ? 0.0 : static_cast<double>(out->checked_in) / expected;
  return true;
}

StatsService::Overview StatsService::Summarize() {
  Overview overview;
  ActivityQuery query;
  query.has_status = true;
  query.status = ActivityStatus::kFinished;
  std::vector<Activity> finished = activities_.Search(query);
  double total_rate = 0.0;
  int counted = 0;
  std::time_t raw = std::time(nullptr);
  std::tm month{};
  localtime_r(&raw, &month);
  const int this_month = month.tm_mon;
  ActivityQuery all;
  all.has_status = true;
  all.status = ActivityStatus::kPublished;
  for (const auto& activity : activities_.Search(all)) {
    std::time_t start = static_cast<std::time_t>(activity.start_time);
    std::tm local{};
    localtime_r(&start, &local);
    if (local.tm_mon == this_month) ++overview.published_this_month;
  }
  for (const auto& activity : finished) {
    ActivityStats stats;
    if (!Compute(activity.id, &stats)) continue;
    total_rate += stats.signup_rate;
    ++counted;
  }
  overview.average_checkin_rate = counted == 0 ? 0.0 : total_rate / counted;
  overview.blacklisted = static_cast<int>(users_.ListBlacklisted().size());
  std::time_t begin = raw;
  std::time_t end = raw;
  overview.total_registrations = static_cast<int>(
      registrations_.TotalConfirmedInRange(begin - 365 * 24 * 3600, end));
  return overview;
}

std::vector<User> StatsService::Blacklist() {
  std::vector<User> list = users_.ListBlacklisted();
  for (auto& user : list) user.name = DecryptedName(user);
  return list;
}

bool StatsService::Release(std::int64_t user_id, std::string* error) {
  if (!users_.SetBlacklisted(user_id, false)) {
    *error = "解除黑名单失败";
    return false;
  }
  users_.UpdateAbsence(user_id, 0, false);
  log_->Write(0, "blacklist.release", "user", user_id);
  return true;
}

bool StatsService::ExportRoster(const Session& actor, std::int64_t activity_id,
                                const std::string& path, std::string* error) {
  if (!CheckPermission(actor, "stats", error)) return false;
  std::vector<Registration> list = registrations_.ListByActivity(activity_id);
  std::ofstream out(path.c_str());
  if (!out) {
    *error = "无法写入文件";
    return false;
  }
  out << "学号,姓名,状态,报名时间\n";
  for (const auto& item : list) {
    User user;
    std::string student_no = "-";
    std::string name = "**";
    if (users_.FindById(item.user_id, &user)) {
      student_no = user.student_no;
      name = MaskName(DecryptedName(user));
    }
    out << CsvField(student_no) << "," << CsvField(name) << ","
        << CsvField(Label(item.status)) << ","
        << CsvField(FormatTime(item.joined_at)) << "\n";
  }
  log_->Write(actor.user_id, "stats.export", "activity", activity_id);
  return true;
}

}  // namespace ticket
