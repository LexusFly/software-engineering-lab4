// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 集成测试：按"注册登录 -> 发布活动 -> 审核 -> 查询名额 -> 报名 -> 候补递补 ->
// 验票 -> 统计导出"的顺序串起 6 个业务模块，验证模块之间的协作。
// 运行方式：make test

#include <cstdio>
#include <string>

#include "src/domain.h"
#include "src/services.h"
#include "src/store.h"

namespace {

int g_failed = 0;

void Check(bool condition, const std::string& name) {
  if (!condition) {
    std::printf("[FAIL] %s\n", name.c_str());
    ++g_failed;
  } else {
    std::printf("[ ok ] %s\n", name.c_str());
  }
}

}  // namespace

int main() {
  using ticket::Activity;
  using ticket::ActivityQuery;
  using ticket::ActivityService;
  using ticket::ActivityStatus;
  using ticket::AuthService;
  using ticket::CheckinService;
  using ticket::Database;
  using ticket::InitSchema;
  using ticket::LogService;
  using ticket::MemberTag;
  using ticket::QueryService;
  using ticket::Registration;
  using ticket::RegistrationService;
  using ticket::RegistrationStatus;
  using ticket::Role;
  using ticket::Session;
  using ticket::StatsService;

  const std::string db_path = "/tmp/lab4_integration.db";
  std::remove(db_path.c_str());

  Database db;
  std::string error;
  if (!db.Open(db_path, &error) || !InitSchema(&db, &error)) {
    std::printf("[FAIL] 初始化数据库：%s\n", error.c_str());
    return 1;
  }

  LogService log(&db);
  AuthService auth(&db, &log);
  ActivityService activities(&db, &log);
  QueryService queries(&db);
  RegistrationService registrations(&db, &log);
  CheckinService checkin(&db, &log);
  StatsService stats(&db, &log);

  // 模块一：认证（注册管理员、发布者、三个参与者）。
  Session admin;
  Session publisher;
  Session alice;
  Session bob;
  Session carol;
  Check(auth.Register("900000001", "123456", "管理员", Role::kAdmin,
                      MemberTag::kClub, &admin, &error),
        "认证：注册管理员");
  Check(auth.Register("900000002", "123456", "发布者", Role::kPublisher,
                      MemberTag::kExternal, &publisher, &error),
        "认证：注册发布者");
  Check(auth.Register("900000003", "123456", "甲同学", Role::kParticipant,
                      MemberTag::kClub, &alice, &error),
        "认证：注册社团参与者甲");
  Check(auth.Register("900000004", "123456", "乙同学", Role::kParticipant,
                      MemberTag::kClub, &bob, &error),
        "认证：注册社团参与者乙");
  Check(auth.Register("900000005", "123456", "丙同学", Role::kParticipant,
                      MemberTag::kExternal, &carol, &error),
        "认证：注册外部参与者丙");
  Session checker;
  Check(auth.Register("900000006", "123456", "检票员", Role::kChecker,
                      MemberTag::kClub, &checker, &error),
        "认证：注册检票员");
  Check(auth.Login("900000006", "123456", &checker, &error),
        "认证：检票员重新登录");

  // 模块二：活动管理（创建 -> 提交审核 -> 审核发布）。
  Activity activity;
  activity.title = "集成测试活动";
  activity.location = "逸夫楼 101";
  activity.start_time = ticket::Now() + 7200;
  activity.signup_deadline = ticket::Now() + 3600;
  activity.price_cents = 1000;
  activity.quota_club = 1;
  activity.quota_external = 1;
  Check(activities.Create(publisher, &activity, &error), "活动：创建草稿");
  Check(activities.SubmitForReview(publisher, activity.id, &error),
        "活动：提交审核");
  Check(activities.Approve(admin, activity.id, &error), "活动：审核发布");

  // 模块三：查询（关键词、剩余名额）。
  ActivityQuery query;
  query.has_status = true;
  query.status = ActivityStatus::kPublished;
  query.keyword = "集成测试";
  Check(queries.Search(query).size() == 1, "查询：关键词命中已发布活动");
  Check(queries.Remaining(activity, MemberTag::kClub) == 1,
        "查询：社团名额初始为 1");
  Check(queries.Remaining(activity, MemberTag::kExternal) == 1,
        "查询：外部名额初始为 1");

  // 模块四：报名与候补（名额用完后进入候补，取消后顺位递补）。
  Registration first;
  Registration second;
  Registration third;
  Check(registrations.Signup(alice, activity.id, &first, &error) &&
            first.status == RegistrationStatus::kConfirmed,
        "报名：甲（社团）直接确认");
  Check(registrations.Signup(bob, activity.id, &second, &error) &&
            second.status == RegistrationStatus::kWaiting,
        "报名：乙（社团名额已满）进入候补");
  Check(registrations.Signup(carol, activity.id, &third, &error) &&
            third.status == RegistrationStatus::kConfirmed,
        "报名：丙（外部）直接确认");
  Check(queries.TotalRemaining(activity) == 0, "查询：名额已用尽");
  Check(registrations.Cancel(alice, first.id, &error), "报名：甲取消报名");
  Registration promoted;
  Check(registrations.MyRegistrations(bob).size() == 1 &&
            registrations.MyRegistrations(bob)[0].status ==
                RegistrationStatus::kConfirmed &&
            registrations.MyRegistrations(bob)[0].confirm_deadline > 0,
        "候补：甲取消后乙自动递补并带上确认时限");
  Check(queries.Remaining(activity, MemberTag::kClub) == 0,
        "查询：递补后社团名额仍为 0");
  Check(registrations.ConfirmWaiting(bob, second.id, &error),
        "候补：乙确认递补名额");
  (void)promoted;

  // 模块五：验票（首次签到成功，重复核验被拦截）。
  ticket::TicketCode ticket;
  Check(registrations.FindTicket(second.id, &ticket), "验票：查到乙的验证码");
  const auto first_check = checkin.Verify(checker, ticket.code);
  Check(first_check.ok && !first_check.duplicate, "验票：首次核验成功");
  const auto duplicate_check = checkin.Verify(checker, ticket.code);
  Check(duplicate_check.ok && duplicate_check.duplicate,
        "验票：重复核验被识别为已签到");

  // 模块六：统计与导出。
  const auto overview = stats.Summarize();
  Check(overview.total_registrations >= 0, "统计：总览可计算");
  const std::string csv_path = "/tmp/lab4_roster.csv";
  Check(stats.ExportRoster(admin, activity.id, csv_path, &error),
        "统计：导出报名名单");

  std::printf(g_failed == 0 ? "集成测试全部通过\n" : "集成测试有失败\n");
  std::remove(db_path.c_str());
  return g_failed == 0 ? 0 : 1;
}
