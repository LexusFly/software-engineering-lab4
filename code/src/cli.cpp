// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 命令行界面：登录、活动查询、报名、发布、审核、验票、统计与日志。

#include "src/cli.h"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "src/crypto.h"
#include "src/domain.h"
#include "src/services.h"
#include "src/store.h"

namespace ticket {
namespace {

struct App {
  Database db;
  LogService log;
  AuthService auth;
  ActivityService activities;
  QueryService queries;
  RegistrationService registrations;
  CheckinService checkin;
  StatsService stats;
  Session session;

  explicit App(const std::string& path)
      : log(&db),
        auth(&db, &log),
        activities(&db, &log),
        queries(&db),
        registrations(&db, &log),
        checkin(&db, &log),
        stats(&db, &log),
        path_(path) {}

  bool Boot(std::string* error) {
    if (!db.Open(path_, error)) return false;
    return InitSchema(&db, error);
  }

 private:
  std::string path_;
};

std::string Ask(std::istream* in, std::ostream* out,
                const std::string& prompt) {
  *out << prompt;
  std::string line;
  if (!std::getline(*in, line)) return std::string();
  return line;
}

int AskInt(std::istream* in, std::ostream* out, const std::string& prompt) {
  const std::string text = Ask(in, out, prompt);
  try {
    return std::stoi(text);
  } catch (...) {
    return -1;
  }
}

void DumpActivities(const std::vector<Activity>& list, QueryService* queries,
                    std::ostream* out) {
  if (list.empty()) {
    *out << "  （没有符合条件的活动）\n";
    return;
  }
  for (const auto& item : list) {
    *out << "  #" << item.id << " " << item.title << " | "
         << FormatTime(item.start_time) << " | " << item.location << " | 票价 "
         << FormatMoney(item.price_cents) << " | " << Label(item.status)
         << " | 剩余名额 " << queries->TotalRemaining(item) << "\n";
  }
}

void ListMyRegistrations(App* app, std::ostream* out) {
  const auto list = app->registrations.MyRegistrations(app->session);
  if (list.empty()) {
    *out << "  （还没有报名记录）\n";
    return;
  }
  for (const auto& item : list) {
    *out << "  记录 #" << item.id << " 活动 #" << item.activity_id << " "
         << Label(item.status);
    TicketCode ticket;
    if (app->registrations.FindTicket(item.id, &ticket)) {
      *out << " 验证码 " << ticket.code << (ticket.used ? "（已使用）" : "");
    }
    *out << "\n";
  }
}

void ParticipantMenu(App* app, std::istream* in, std::ostream* out) {
  bool running = true;
  while (running) {
    *out << "\n[参与者] 1 查询活动  2 我的报名  3 取消报名  4 确认候补  0 "
            "退出\n";
    const int choice = AskInt(in, out, "> ");
    switch (choice) {
      case 1: {
        ActivityQuery query;
        query.has_status = true;
        query.status = ActivityStatus::kPublished;
        query.keyword = Ask(in, out, "关键词（回车跳过）：");
        const auto list = app->queries.Search(query);
        DumpActivities(list, &app->queries, out);
        const int id = AskInt(in, out, "报名活动编号（0 跳过）：");
        if (id > 0) {
          Registration record;
          std::string error;
          if (app->registrations.Signup(app->session, id, &record, &error)) {
            *out << "报名结果：" << Label(record.status);
            if (record.queue_no > 0)
              *out << "，候补第 " << record.queue_no << " 位";
            *out << "\n";
          } else {
            *out << "失败：" << error << "\n";
          }
        }
        break;
      }
      case 2:
        ListMyRegistrations(app, out);
        break;
      case 3: {
        const int id = AskInt(in, out, "要取消的记录编号：");
        std::string error;
        if (app->registrations.Cancel(app->session, id, &error)) {
          *out << "已取消，名额已释放\n";
        } else {
          *out << "失败：" << error << "\n";
        }
        break;
      }
      case 4: {
        const int id = AskInt(in, out, "要确认的记录编号：");
        std::string error;
        if (app->registrations.ConfirmWaiting(app->session, id, &error)) {
          *out << "候补已确认\n";
        } else {
          *out << "失败：" << error << "\n";
        }
        break;
      }
      case 0:
        running = false;
        break;
      default:
        break;
    }
  }
}

void PublisherMenu(App* app, std::istream* in, std::ostream* out) {
  bool running = true;
  while (running) {
    *out << "\n[发布者] 1 我的活动  2 新建活动  3 提交审核  0 退出\n";
    const int choice = AskInt(in, out, "> ");
    switch (choice) {
      case 1: {
        const auto list = app->activities.ListOwn(app->session);
        if (list.empty()) {
          *out << "  （还没有创建活动）\n";
        }
        for (const auto& item : list) {
          *out << "  #" << item.id << " " << item.title << " | "
               << Label(item.status) << " | " << FormatTime(item.start_time)
               << "\n";
        }
        break;
      }
      case 2: {
        Activity activity;
        activity.title = Ask(in, out, "活动名称：");
        activity.location = Ask(in, out, "地点：");
        activity.description = Ask(in, out, "简介：");
        const std::string start = Ask(in, out, "开始时间(YYYY-MM-DD HH:MM)：");
        const std::string deadline =
            Ask(in, out, "报名截止(YYYY-MM-DD HH:MM)：");
        const int price = AskInt(in, out, "票价（元，整数）：");
        activity.quota_club = AskInt(in, out, "社团名额：");
        activity.quota_external = AskInt(in, out, "外部名额：");
        activity.price_cents = price > 0 ? price * 100 : 0;
        ParseTime(start, &activity.start_time);
        ParseTime(deadline, &activity.signup_deadline);
        std::string error;
        if (app->activities.Create(app->session, &activity, &error)) {
          *out << "已创建，活动编号 " << activity.id << "\n";
        } else {
          *out << "失败：" << error << "\n";
        }
        break;
      }
      case 3: {
        const int id = AskInt(in, out, "要提交审核的活动编号：");
        std::string error;
        if (app->activities.SubmitForReview(app->session, id, &error)) {
          *out << "已提交审核\n";
        } else {
          *out << "失败：" << error << "\n";
        }
        break;
      }
      case 0:
        running = false;
        break;
      default:
        break;
    }
  }
}

void AdminMenu(App* app, std::istream* in, std::ostream* out) {
  bool running = true;
  while (running) {
    *out << "\n[管理员] 1 待审核  2 审核发布  3 取消活动  4 统计  5 黑名单"
            "  6 日志  7 导出名单  0 退出\n";
    const int choice = AskInt(in, out, "> ");
    switch (choice) {
      case 1: {
        const auto list = app->activities.ListPending(app->session);
        DumpActivities(list, &app->queries, out);
        break;
      }
      case 2: {
        const int id = AskInt(in, out, "审核通过的活动编号：");
        std::string error;
        if (app->activities.Approve(app->session, id, &error)) {
          *out << "已发布\n";
        } else {
          *out << "失败：" << error << "\n";
        }
        break;
      }
      case 3: {
        const int id = AskInt(in, out, "取消的活动编号：");
        std::string error;
        if (app->activities.Cancel(app->session, id, &error)) {
          *out << "已取消\n";
        } else {
          *out << "失败：" << error << "\n";
        }
        break;
      }
      case 4: {
        const int id = AskInt(in, out, "活动编号：");
        StatsService::ActivityStats stats;
        if (app->stats.Compute(id, &stats)) {
          *out << "  容量 " << stats.capacity << "，已报名 "
               << stats.confirmed + stats.checked_in << "，已签到 "
               << stats.checked_in << "，缺席 " << stats.absent << "，候补 "
               << stats.waiting << "，签到率 "
               << static_cast<int>(stats.signup_rate * 100) << "%\n";
        } else {
          *out << "活动不存在\n";
        }
        break;
      }
      case 5: {
        const auto list = app->stats.Blacklist();
        if (list.empty()) *out << "  （黑名单为空）\n";
        for (const auto& user : list) {
          *out << "  用户 #" << user.id << " " << user.student_no << " "
               << user.name << " 缺席 " << user.absence_count << " 次\n";
        }
        const int id = AskInt(in, out, "解除黑名单的用户编号（0 跳过）：");
        if (id > 0) {
          std::string error;
          *out << (app->stats.Release(id, &error) ? "已解除\n"
                                                  : "失败：" + error + "\n");
        }
        break;
      }
      case 6: {
        const auto list = app->log.Query(0, std::string(), 0, Now() + 86400);
        for (const auto& item : list) {
          *out << "  " << FormatTime(item.created_at) << " 用户 "
               << item.user_id << " " << item.action << " " << item.target_type
               << "#" << item.target_id << "\n";
        }
        break;
      }
      case 7: {
        const int id = AskInt(in, out, "活动编号：");
        const std::string path = Ask(in, out, "导出文件路径：");
        std::string error;
        if (app->stats.ExportRoster(app->session, id, path, &error)) {
          *out << "已导出到 " << path << "\n";
        } else {
          *out << "失败：" << error << "\n";
        }
        break;
      }
      case 0:
        running = false;
        break;
      default:
        break;
    }
  }
}

void CheckerMenu(App* app, std::istream* in, std::ostream* out) {
  bool running = true;
  while (running) {
    *out << "\n[检票] 1 核验验证码  0 退出\n";
    const int choice = AskInt(in, out, "> ");
    if (choice == 1) {
      const std::string code = Ask(in, out, "验证码：");
      const auto result = app->checkin.Verify(app->session, code);
      *out << result.message << "\n";
      if (result.ok) {
        *out << "  报名记录 #" << result.registration.id << " 状态 "
             << Label(result.registration.status) << "\n";
      }
    } else if (choice == 0) {
      running = false;
    }
  }
}

bool RegisterUser(App* app, std::istream* in, std::ostream* out) {
  const std::string student_no = Ask(in, out, "学号：");
  const std::string password = Ask(in, out, "密码：");
  const std::string name = Ask(in, out, "姓名：");
  const int role = AskInt(in, out, "角色 1 参与者 2 发布者 3 检票 4 管理员：");
  const int tag = AskInt(in, out, "身份 1 社团成员 2 外部人员：");
  const Role roles[] = {Role::kParticipant, Role::kPublisher, Role::kChecker,
                        Role::kAdmin};
  std::string error;
  const bool ok = app->auth.Register(
      student_no, password, name, roles[role >= 1 && role <= 4 ? role - 1 : 0],
      tag == 1 ? MemberTag::kClub : MemberTag::kExternal, &app->session,
      &error);
  if (!ok) *out << "注册失败：" << error << "\n";
  return ok;
}

void SeedDemo(App* app, std::ostream* out) {
  UserDao users(&app->db);
  User existing;
  if (users.FindByStudentNo("221098218", &existing)) return;
  struct SeedUser {
    const char* student_no;
    const char* name;
    Role role;
    MemberTag tag;
  };
  const SeedUser seeds[] = {
      {"221098218", "凌志豪", Role::kAdmin, MemberTag::kClub},
      {"221098219", "张三", Role::kParticipant, MemberTag::kClub},
      {"221098220", "李四", Role::kParticipant, MemberTag::kExternal},
      {"221098221", "王五", Role::kPublisher, MemberTag::kExternal},
      {"221098222", "赵六", Role::kChecker, MemberTag::kClub},
  };
  Session session;
  for (const auto& seed : seeds) {
    std::string error;
    app->auth.Register(seed.student_no, "123456", seed.name, seed.role,
                       seed.tag, &session, &error);
  }
  *out << "已写入 5 个演示账号（密码均为 123456）\n";
}

}  // namespace

int RunApp(const std::string& db_path, bool seed, std::istream* in,
           std::ostream* out) {
  App app(db_path);
  std::string error;
  if (!app.Boot(&error)) {
    *out << "打开数据库失败：" << error << "\n";
    return 1;
  }
  if (seed) SeedDemo(&app, out);
  bool running = true;
  while (running) {
    *out << "\n=== 活动票务与报名系统 ===\n"
            "1 登录  2 注册  0 退出\n";
    const int choice = AskInt(in, out, "> ");
    if (choice == 1) {
      const std::string student_no = Ask(in, out, "学号：");
      const std::string password = Ask(in, out, "密码：");
      std::string message;
      if (!app.auth.Login(student_no, password, &app.session, &message)) {
        *out << "登录失败：" << message << "\n";
        continue;
      }
      *out << "欢迎，" << app.session.name << "（" << Label(app.session.role)
           << "）\n";
      app.registrations.ExpireConfirmations();
      switch (app.session.role) {
        case Role::kParticipant:
          ParticipantMenu(&app, in, out);
          break;
        case Role::kPublisher:
          PublisherMenu(&app, in, out);
          break;
        case Role::kChecker:
          CheckerMenu(&app, in, out);
          break;
        case Role::kAdmin:
          AdminMenu(&app, in, out);
          break;
      }
    } else if (choice == 2) {
      RegisterUser(&app, in, out);
    } else {
      running = false;
    }
  }
  return 0;
}

int RunDemo(const std::string& db_path, std::ostream* out) {
  App app(db_path);
  std::string error;
  if (!app.Boot(&error)) {
    *out << "打开数据库失败：" << error << "\n";
    return 1;
  }
  SeedDemo(&app, out);
  Session admin;
  app.auth.Login("221098218", "123456", &admin, &error);
  Session publisher;
  app.auth.Login("221098221", "123456", &publisher, &error);
  Session alice;
  app.auth.Login("221098219", "123456", &alice, &error);
  Session bob;
  app.auth.Login("221098220", "123456", &bob, &error);
  Session checker;
  app.auth.Login("221098222", "123456", &checker, &error);

  Activity activity;
  activity.title = "校园音乐节";
  activity.location = "方肇周体育馆";
  activity.description = "社团年度演出";
  activity.start_time = Now() + 86400 * 7;
  activity.signup_deadline = Now() + 86400 * 5;
  activity.price_cents = 0;
  activity.quota_club = 1;
  activity.quota_external = 1;
  app.activities.Create(publisher, &activity, &error);
  app.activities.SubmitForReview(publisher, activity.id, &error);
  app.activities.Approve(admin, activity.id, &error);
  *out << "活动 #" << activity.id << " 已发布，社团名额 1、外部名额 1\n";

  Registration r1;
  Registration r2;
  Registration r3;
  app.registrations.Signup(alice, activity.id, &r1, &error);
  app.registrations.Signup(bob, activity.id, &r2, &error);
  app.registrations.Signup(admin, activity.id, &r3, &error);
  *out << "张三报名 -> " << Label(r1.status) << "\n";
  *out << "李四报名 -> " << Label(r2.status) << "\n";
  *out << "管理员报名 -> " << Label(r3.status);
  if (r3.queue_no > 0) *out << "（候补第 " << r3.queue_no << " 位）";
  *out << "\n";

  app.registrations.Cancel(alice, r1.id, &error);
  RegistrationDao dao(&app.db);
  Registration reloaded;
  dao.FindById(r3.id, &reloaded);
  *out << "张三取消后，管理员候补 -> " << Label(reloaded.status) << "（请于 "
       << FormatTime(reloaded.confirm_deadline) << " 前确认）\n";

  app.registrations.ConfirmWaiting(admin, r3.id, &error);
  dao.FindById(r3.id, &reloaded);
  *out << "管理员确认候补 -> " << Label(reloaded.status) << "\n";

  TicketCode ticket;
  if (app.registrations.FindTicket(r2.id, &ticket)) {
    const auto result = app.checkin.Verify(checker, ticket.code);
    *out << "李四验证码 " << ticket.code << " 核验：" << result.message << "\n";
    const auto again = app.checkin.Verify(checker, ticket.code);
    *out << "重复核验：" << again.message << "\n";
  }
  StatsService::ActivityStats stats;
  app.stats.Compute(activity.id, &stats);
  *out << "统计：已报名 " << stats.confirmed + stats.checked_in << "，已签到 "
       << stats.checked_in << "，候补 " << stats.waiting << "，签到率 "
       << static_cast<int>(stats.signup_rate * 100) << "%\n";
  return 0;
}

}  // namespace ticket
