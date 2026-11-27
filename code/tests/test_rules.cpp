// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 规则层单元自测：状态机、时间与金额格式化、姓名加密往返、
// 限额与候补、黑名单阈值。运行方式：make test

#include <cstdio>
#include <cstdlib>
#include <string>

#include "src/crypto.h"
#include "src/domain.h"
#include "src/services.h"
#include "src/store.h"

namespace {

int g_failed = 0;

void Expect(bool condition, const std::string& name) {
  if (!condition) {
    std::printf("[FAIL] %s\n", name.c_str());
    ++g_failed;
  } else {
    std::printf("[ ok ] %s\n", name.c_str());
  }
}

void TestStateMachine() {
  using ticket::CanTransition;
  using ticket::RegistrationStatus;
  Expect(CanTransition(RegistrationStatus::kWaiting,
                       RegistrationStatus::kConfirmed),
         "候补 -> 已报名 允许");
  Expect(CanTransition(RegistrationStatus::kConfirmed,
                       RegistrationStatus::kCheckedIn),
         "已报名 -> 已签到 允许");
  Expect(!CanTransition(RegistrationStatus::kCheckedIn,
                        RegistrationStatus::kCancelled),
         "已签到 -> 已取消 不允许");
  Expect(!CanTransition(RegistrationStatus::kAbsent,
                        RegistrationStatus::kConfirmed),
         "缺席 -> 已报名 不允许");
}

void TestFormatting() {
  ticket::Timestamp value = 0;
  Expect(ticket::ParseTime("2026-11-29 23:59", &value), "时间解析成功");
  Expect(ticket::FormatTime(value) == "2026-11-29 23:59", "时间往返一致");
  Expect(ticket::FormatMoney(1250) == "12.50", "金额格式化为两位小数");
}

void TestCrypto() {
  const std::string salt = ticket::MakeSalt();
  const std::string first = ticket::HashPassword("123456", salt);
  const std::string second = ticket::HashPassword("123456", salt);
  Expect(first == second, "同一盐值散列结果稳定");
  Expect(first != ticket::HashPassword("1234567", salt), "不同口令散列不同");
  const std::string cipher = ticket::EncryptName("凌志豪", ticket::NameKey());
  std::string plain;
  Expect(ticket::DecryptName(cipher, ticket::NameKey(), &plain),
         "姓名解密成功");
  Expect(plain == "凌志豪", "姓名往返一致");
  Expect(ticket::MaskName("凌志豪") == "凌**", "姓名脱敏规则");
}

void TestRegistrationFlow() {
  const std::string path = "/tmp/ticket_selftest.db";
  std::remove(path.c_str());
  ticket::Database db;
  std::string error;
  Expect(db.Open(path, &error), "打开测试库");
  Expect(ticket::InitSchema(&db, &error), "初始化表结构");
  ticket::LogService log(&db);
  ticket::AuthService auth(&db, &log);
  ticket::ActivityService activities(&db, &log);
  ticket::RegistrationService registrations(&db, &log);

  ticket::Session publisher;
  Expect(auth.Register("221098221", "123456", "王五", ticket::Role::kPublisher,
                       ticket::MemberTag::kClub, &publisher, &error),
         "注册发布者");
  ticket::Session alice;
  ticket::Session bob;
  Expect(
      auth.Register("221098219", "123456", "张三", ticket::Role::kParticipant,
                    ticket::MemberTag::kClub, &alice, &error),
      "注册参与者甲");
  Expect(
      auth.Register("221098220", "123456", "李四", ticket::Role::kParticipant,
                    ticket::MemberTag::kClub, &bob, &error),
      "注册参与者乙");

  ticket::Activity activity;
  activity.title = "测试活动";
  activity.location = "机房";
  activity.start_time = ticket::Now() + 86400;
  activity.signup_deadline = ticket::Now() + 3600;
  activity.quota_club = 1;
  activity.quota_external = 1;
  Expect(activities.Create(publisher, &activity, &error), "创建活动");
  Expect(activities.SubmitForReview(publisher, activity.id, &error),
         "提交审核");

  ticket::Session admin;
  Expect(auth.Register("221098218", "123456", "管理员", ticket::Role::kAdmin,
                       ticket::MemberTag::kClub, &admin, &error),
         "注册管理员");
  Expect(activities.Approve(admin, activity.id, &error), "审核发布");

  ticket::Registration first;
  ticket::Registration second;
  Expect(registrations.Signup(alice, activity.id, &first, &error),
         "甲报名成功");
  Expect(first.status == ticket::RegistrationStatus::kConfirmed,
         "甲名额充足直接确认");
  Expect(registrations.Signup(bob, activity.id, &second, &error), "乙报名成功");
  Expect(second.status == ticket::RegistrationStatus::kWaiting,
         "乙名额已满进入候补");
  Expect(!registrations.Signup(alice, activity.id, &first, &error),
         "重复报名被拦截");

  Expect(registrations.Cancel(alice, first.id, &error), "甲取消报名");
  ticket::RegistrationDao dao(&db);
  ticket::Registration reloaded;
  dao.FindById(second.id, &reloaded);
  Expect(reloaded.status == ticket::RegistrationStatus::kConfirmed,
         "乙被顺位提升");
  Expect(reloaded.confirm_deadline > 0, "顺位后带确认时限");

  Expect(registrations.ConfirmWaiting(bob, second.id, &error), "乙确认候补");
  std::remove(path.c_str());
}

}  // namespace

int main() {
  TestStateMachine();
  TestFormatting();
  TestCrypto();
  TestRegistrationFlow();
  if (g_failed == 0) {
    std::printf("全部用例通过\n");
    return 0;
  }
  std::printf("失败用例 %d 个\n", g_failed);
  return 1;
}
