// Copyright (c) 2026 Ling Zhihao. All rights reserved.
//
// 极简 HTTP 服务器与页面渲染：登录、活动查询与报名、我的报名、
// 发布活动、审核、验票、统计、黑名单、日志、导出。

#include "src/web.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "src/cli.h"
#include "src/crypto.h"
#include "src/domain.h"
#include "src/services.h"
#include "src/store.h"

namespace ticket {
namespace {

const char kStyle[] =
    "<style>"
    "*{box-sizing:border-box}"
    ":root{--bg:#f4f6fa;--card:#fff;--line:#e6e9f0;--text:#1f2430;"
    "--muted:#7b8494;--brand:#3b5bdb;--brand-dark:#2f49af;--sidebar:#1e2436}"
    "body{margin:0;background:var(--bg);color:var(--text);"
    "font:14px/1.6 -apple-system,'PingFang SC','Microsoft YaHei',sans-serif;"
    "-webkit-font-smoothing:antialiased}"
    "a{color:var(--brand)}"
    ".app{display:flex;min-height:100vh}"
    ".sidebar{width:232px;flex:0 0 232px;background:var(--sidebar);color:#c2cbe0;"
    "display:flex;flex-direction:column;padding:20px 14px;"
    "position:sticky;top:0;height:100vh}"
    ".brand{font-size:15px;font-weight:700;color:#fff;padding:4px 10px 18px;"
    "letter-spacing:.5px}"
    ".brand small{display:block;font-weight:400;font-size:11px;color:#8892a8;"
    "margin-top:3px;letter-spacing:.3px}"
    ".sidebar nav{display:flex;flex-direction:column;gap:2px;flex:1;"
    "overflow-y:auto}"
    ".nav-item{display:flex;align-items:center;gap:10px;padding:9px 10px;"
    "border-radius:8px;color:#c2cbe0;text-decoration:none;font-size:13.5px;"
    "transition:background .12s}"
    ".nav-item:hover{background:#2a3350;color:#fff}"
    ".nav-item.active{background:var(--brand);color:#fff;font-weight:600}"
    ".nav-item .ico{width:16px;text-align:center;font-size:13px;opacity:.9}"
    ".me{margin-top:14px;padding:10px;border-radius:10px;background:#262e45;"
    "display:flex;gap:10px;align-items:center;font-size:12.5px}"
    ".me b{display:block;color:#fff;font-size:13px;font-weight:600}"
    ".me small{color:#8892a8}"
    ".avatar{width:32px;height:32px;border-radius:50%;background:var(--brand);"
    "color:#fff;display:flex;align-items:center;justify-content:center;"
    "font-weight:600;flex:0 0 32px}"
    ".content{flex:1;min-width:0;padding:30px 34px 56px;max-width:1180px;"
    "margin:0 auto}"
    ".page-head{display:flex;align-items:flex-end;justify-content:space-between;"
    "gap:12px;flex-wrap:wrap;margin-bottom:20px}"
    ".page-head h1{font-size:22px;margin:0;letter-spacing:.3px}"
    ".page-head p{margin:5px 0 0;color:var(--muted);font-size:13px}"
    ".card{background:var(--card);border:1px solid var(--line);border-radius:12px;"
    "padding:18px 20px;margin-bottom:16px;box-shadow:0 1px 2px rgba(20,28,50,.04)}"
    ".card h2{font-size:13.5px;margin:0 0 14px;color:#3a4256;font-weight:600;"
    "display:flex;align-items:center;justify-content:space-between;gap:10px}"
    ".grid{display:grid;gap:16px;margin-bottom:16px}"
    ".grid.kpi{grid-template-columns:repeat(auto-fit,minmax(170px,1fr))}"
    ".kpi{background:#fff;border:1px solid var(--line);border-radius:12px;"
    "padding:16px 18px;box-shadow:0 1px 2px rgba(20,28,50,.04)}"
    ".kpi .label{color:var(--muted);font-size:12.5px}"
    ".kpi .value{font-size:26px;font-weight:700;margin-top:6px;"
    "letter-spacing:.5px;color:#1b2340}"
    ".table-wrap{overflow-x:auto;margin:0 -4px}"
    ".table-wrap table{min-width:660px}"
    ".form-grid{display:grid;gap:14px;margin-bottom:14px;"
    "grid-template-columns:repeat(auto-fit,minmax(210px,1fr))}"
    "table{width:100%;border-collapse:collapse;font-size:13.5px}"
    "th,td{text-align:left;padding:11px 10px;border-bottom:1px solid var(--line);"
    "vertical-align:middle}"
    "th{color:var(--muted);font-weight:600;font-size:11.5px;"
    "text-transform:uppercase;letter-spacing:.5px;white-space:nowrap}"
    "tbody tr:hover{background:#fafbff}"
    "tr:last-child td{border-bottom:0}"
    "td form{display:inline}"
    "input,select{padding:9px 11px;border:1px solid #d6dbe6;border-radius:8px;"
    "font:inherit;background:#fff;min-width:150px;color:var(--text)}"
    "input::placeholder{color:#a9b1c0}"
    "input:focus,select:focus{outline:2px solid #cdd8ff;outline-offset:0;"
    "border-color:var(--brand)}"
    "button{padding:9px 16px;border:0;border-radius:8px;background:var(--brand);"
    "color:#fff;font:inherit;font-weight:600;cursor:pointer;white-space:nowrap}"
    "button:hover{background:var(--brand-dark)}"
    "button.ghost{background:#eef1f8;color:#3a4256}"
    "button.ghost:hover{background:#e3e8f4}"
    "button.danger{background:#fdeaea;color:#b3261e}"
    "button.danger:hover{background:#f9d7d5}"
    ".row{display:flex;gap:10px;flex-wrap:wrap;align-items:center}"
    ".muted{color:var(--muted);font-size:12.5px}"
    ".ok{color:#0f8a4a;background:#e8f7ef;border:1px solid #bfe9d2;"
    "padding:9px 12px;border-radius:8px;font-size:13px;margin:0}"
    ".err{color:#b3261e;background:#fdeaea;border:1px solid #f7c9c6;"
    "padding:9px 12px;border-radius:8px;font-size:13px;margin:10px 0 0}"
    ".pill{display:inline-block;padding:3px 10px;border-radius:999px;"
    "font-size:12px;font-weight:600;white-space:nowrap}"
    ".pill.blue{background:#e7edff;color:#3355c9}"
    ".pill.green{background:#e5f7ed;color:#0f8a4a}"
    ".pill.amber{background:#fff4e0;color:#a86a00}"
    ".pill.gray{background:#eef1f6;color:#6b7385}"
    ".pill.red{background:#fdeaea;color:#b3261e}"
    ".empty{padding:26px 10px;text-align:center;color:var(--muted);font-size:13px}"
    ".login-wrap{min-height:100vh;display:grid;place-items:center;padding:28px;"
    "background:linear-gradient(140deg,#1b2033 0%,#2f3b63 45%,#3b5bdb 100%)}"
    ".login-card{width:100%;max-width:430px;background:#fff;border-radius:16px;"
    "padding:30px 30px 26px;box-shadow:0 24px 60px rgba(10,16,40,.35)}"
    ".login-card h1{font-size:20px;margin:0 0 6px;letter-spacing:.3px}"
    ".login-card .sub{color:var(--muted);font-size:13px;margin:0 0 22px}"
    ".field{display:flex;flex-direction:column;gap:6px;margin-bottom:12px}"
    ".field label{font-size:12.5px;color:#4a5266;font-weight:600}"
    ".field input,.field select{width:100%;min-width:0}"
    ".btn-block{width:100%;margin-top:4px}"
    ".divider{height:1px;background:var(--line);margin:22px 0}"
    "@media(max-width:820px){.app{flex-direction:column}"
    ".sidebar{width:auto;flex:none;height:auto;position:static;flex-direction:row;"
    "align-items:center;gap:10px;padding:10px 12px;overflow-x:auto}"
    ".brand{padding:0 8px 0 2px;font-size:14px;white-space:nowrap}"
    ".brand small{display:none}"
    ".sidebar nav{flex-direction:row;gap:4px;flex:1}"
    ".nav-item{padding:7px 10px;white-space:nowrap}"
    ".nav-item .ico{display:none}"
    ".me{display:none}"
    ".content{padding:20px 16px 40px}"
    ".page-head h1{font-size:19px}}"
    "</style>";

std::string Escape(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (char c : text) {
    switch (c) {
      case '&':
        out += "&amp;";
        break;
      case '<':
        out += "&lt;";
        break;
      case '>':
        out += "&gt;";
        break;
      case '"':
        out += "&quot;";
        break;
      case '\'':
        out += "&#39;";
        break;
      default:
        out += c;
    }
  }
  return out;
}

int HexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

std::string UrlDecode(const std::string& text) {
  std::string out;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '+') {
      out += ' ';
    } else if (text[i] == '%' && i + 2 < text.size()) {
      const int high = HexValue(text[i + 1]);
      const int low = HexValue(text[i + 2]);
      if (high >= 0 && low >= 0) {
        out += static_cast<char>(high * 16 + low);
        i += 2;
      } else {
        out += text[i];
      }
    } else {
      out += text[i];
    }
  }
  return out;
}

std::map<std::string, std::string> ParsePairs(const std::string& text) {
  std::map<std::string, std::string> result;
  std::stringstream stream(text);
  std::string item;
  while (std::getline(stream, item, '&')) {
    const std::size_t pos = item.find('=');
    if (pos == std::string::npos) {
      result[UrlDecode(item)] = std::string();
    } else {
      result[UrlDecode(item.substr(0, pos))] = UrlDecode(item.substr(pos + 1));
    }
  }
  return result;
}

struct Request {
  std::string method;
  std::string path;
  std::map<std::string, std::string> query;
  std::map<std::string, std::string> form;
  std::string session_id;
};

struct Response {
  int status = 200;
  std::string content_type = "text/html; charset=utf-8";
  std::string body;
  std::vector<std::string> headers;
};

std::string StatusText(int status) {
  switch (status) {
    case 200:
      return "OK";
    case 302:
      return "Found";
    case 404:
      return "Not Found";
    default:
      return "OK";
  }
}

Response Redirect(const std::string& location) {
  Response response;
  response.status = 302;
  response.headers.push_back("Location: " + location);
  return response;
}

std::string Page(const std::string& title, const std::string& nav,
                 const std::string& content) {
  std::string html = "<!doctype html><html lang=\"zh-CN\"><head>";
  html += "<meta charset=\"utf-8\"><title>" + title + " · 活动票务</title>";
  html += "<meta name=\"viewport\" content=\"width=device-width\">";
  html += kStyle;
  html += "</head><body><div class=\"app\"><aside class=\"sidebar\">";
  html += "<div class=\"brand\">活动票务系统<small>Event Ticketing</small></div>";
  html += "<nav>" + nav + "</nav></aside>";
  html += "<main class=\"content\"><div class=\"page-head\"><h1>" + title +
          "</h1></div>" + content + "</main></div></body></html>";
  return html;
}

std::string LoginShell(const std::string& body) {
  std::string html = "<!doctype html><html lang=\"zh-CN\"><head>";
  html += "<meta charset=\"utf-8\"><title>登录 · 活动票务</title>";
  html += "<meta name=\"viewport\" content=\"width=device-width\">";
  html += kStyle;
  html += "</head><body><div class=\"login-wrap\">" + body +
          "</div></body></html>";
  return html;
}

// 应用上下文：持有服务对象与内存会话表。
class WebApp {
 public:
  WebApp(const std::string& db_path, int port)
      : db_path_(db_path),
        port_(port),
        log_(&db_),
        auth_(&db_, &log_),
        activities_(&db_, &log_),
        queries_(&db_),
        registrations_(&db_, &log_),
        checkin_(&db_, &log_),
        stats_(&db_, &log_),
        activity_dao_(&db_) {}

  bool Boot(std::string* error) {
    if (!db_.Open(db_path_, error)) return false;
    return InitSchema(&db_, error);
  }

  void Seed() { SeedDemoData(&db_, &std::cout); }

  int port() const { return port_; }

  Response Handle(Request request);

 private:
  bool EnsureLoggedIn(const Request& request, Session* session);
  std::string NavBar(const Session& session);
  std::string LoginPage(const std::string& error);
  std::string DashboardPage(const Session& session);
  std::string ActivitiesPage(const Session& session,
                             const std::string& keyword,
                             const std::string& message);
  std::string MinePage(const Session& session, const std::string& message);
  std::string PublishPage(const Session& session, const std::string& message);
  std::string ReviewPage(const Session& session, const std::string& message);
  std::string AdminPage(const Session& session, const std::string& message);
  std::string CheckinPage(const Session& session, const std::string& message);
  std::string ExportCsv(const Session& session,
                        const std::map<std::string, std::string>& query);

 private:
  std::string db_path_;
  int port_;
  Database db_;
  LogService log_;
  AuthService auth_;
  ActivityService activities_;
  QueryService queries_;
  RegistrationService registrations_;
  CheckinService checkin_;
  StatsService stats_;
  ActivityDao activity_dao_;
  std::map<std::string, Session> sessions_;
  std::string current_path_;
};

std::string Section(const std::string& title, const std::string& body) {
  std::string inner = body;
  if (body.compare(0, 7, "<table>") == 0) {
    inner = "<div class=\"table-wrap\">" + body + "</div>";
  }
  return "<section class=\"card\"><h2>" + title + "</h2>" + inner +
         "</section>";
}

std::string Kpi(const std::string& label, const std::string& value) {
  return "<div class=\"kpi\"><div class=\"label\">" + label +
         "</div><div class=\"value\">" + value + "</div></div>";
}

std::string StatusTag(RegistrationStatus status) {
  const char* tone = "gray";
  switch (status) {
    case RegistrationStatus::kConfirmed:
      tone = "blue";
      break;
    case RegistrationStatus::kWaiting:
      tone = "amber";
      break;
    case RegistrationStatus::kCheckedIn:
      tone = "green";
      break;
    case RegistrationStatus::kAbsent:
      tone = "red";
      break;
    case RegistrationStatus::kCancelled:
      break;
  }
  return "<span class=\"pill " + std::string(tone) + "\">" + Label(status) +
         "</span>";
}

std::string ActivityTag(ActivityStatus status) {
  const char* tone = "gray";
  switch (status) {
    case ActivityStatus::kDraft:
      break;
    case ActivityStatus::kPending:
      tone = "amber";
      break;
    case ActivityStatus::kPublished:
      tone = "green";
      break;
    case ActivityStatus::kCancelled:
      tone = "red";
      break;
    case ActivityStatus::kFinished:
      tone = "blue";
      break;
  }
  return "<span class=\"pill " + std::string(tone) + "\">" + Label(status) +
         "</span>";
}

// 取 UTF-8 字符串的首个字符，用于头像。
std::string FirstChar(const std::string& text) {
  if (text.empty()) return "?";
  const unsigned char lead = static_cast<unsigned char>(text[0]);
  std::size_t length = 1;
  if ((lead & 0xE0) == 0xC0) {
    length = 2;
  } else if ((lead & 0xF0) == 0xE0) {
    length = 3;
  } else if ((lead & 0xF8) == 0xF0) {
    length = 4;
  }
  if (length > text.size()) length = text.size();
  return text.substr(0, length);
}

bool WebApp::EnsureLoggedIn(const Request& request, Session* session) {
  if (request.session_id.empty()) return false;
  auto it = sessions_.find(request.session_id);
  if (it == sessions_.end()) return false;
  *session = it->second;
  return session->valid;
}

std::string WebApp::NavBar(const Session& session) {
  const bool is_admin = session.role == Role::kAdmin;
  const bool can_publish =
      session.role == Role::kPublisher || is_admin;
  const bool can_check = session.role == Role::kChecker || is_admin;
  struct Link {
    std::string href;
    std::string icon;
    std::string text;
  };
  std::vector<Link> links = {{"/dashboard", "\u25CE", "首页"},
                             {"/activities", "\u2315", "活动查询"},
                             {"/mine", "\u25A4", "我的报名"}};
  if (can_publish) links.push_back({"/publish", "\uFF0B", "发布活动"});
  if (is_admin) {
    links.push_back({"/review", "\u2713", "审核"});
    links.push_back({"/admin", "\u25A6", "统计与日志"});
  }
  if (can_check) links.push_back({"/checkin", "\u25C8", "验票"});
  std::string nav;
  for (const auto& link : links) {
    const bool active = link.href == current_path_;
    nav += "<a class=\"nav-item" + std::string(active ? " active" : "") +
           "\" href=\"" + link.href + "\"><span class=\"ico\">" + link.icon +
           "</span>" + link.text + "</a>";
  }
  nav += "<a class=\"nav-item\" href=\"/logout\"><span class=\"ico\">"
         "\u23FB</span>退出登录</a>";
  nav += "<div class=\"me\"><div class=\"avatar\">" +
         Escape(FirstChar(session.name)) + "</div><div><b>" +
         Escape(session.name) + "</b><small>" + Label(session.role) +
         "</small></div></div>";
  return nav;
}

std::string WebApp::LoginPage(const std::string& error) {
  std::string body =
      "<div class=\"login-card\"><h1>活动票务与报名系统</h1>"
      "<p class=\"sub\">校园社团活动发布、报名与签到</p>"
      "<form method=\"post\" action=\"/login\">"
      "<div class=\"field\"><label>学号</label>"
      "<input name=\"student_no\" placeholder=\"例如 221098218\" required "
      "autofocus></div>"
      "<div class=\"field\"><label>密码</label>"
      "<input name=\"password\" type=\"password\" placeholder=\"密码\" "
      "required></div>";
  if (!error.empty()) body += "<p class=\"err\">" + Escape(error) + "</p>";
  body += "<button class=\"btn-block\">登录</button></form>";
  body += "<div class=\"divider\"></div>";
  body += "<form method=\"post\" action=\"/register\">"
          "<div class=\"field\"><label>还没有账号？现场注册</label>"
          "<input name=\"student_no\" placeholder=\"学号\" required></div>"
          "<div class=\"field\"><input name=\"name\" placeholder=\"姓名\" "
          "required></div>"
          "<div class=\"field\"><input name=\"password\" type=\"password\" "
          "placeholder=\"密码（至少 6 位）\" required></div>"
          "<div class=\"row\"><select name=\"role\">"
          "<option value=\"1\">参与者</option>"
          "<option value=\"2\">发布者</option>"
          "<option value=\"3\">检票人员</option>"
          "<option value=\"4\">管理员</option></select>"
          "<select name=\"tag\"><option value=\"1\">社团成员</option>"
          "<option value=\"2\">外部人员</option></select></div>"
          "<button class=\"btn-block ghost\">注册并登录</button></form>";
  body += "<p class=\"muted\" style=\"margin:16px 0 0;text-align:center\">"
          "演示账号 221098218 / 123456</p></div>";
  return LoginShell(body);
}

std::string WebApp::DashboardPage(const Session& session) {
  std::string content = Section(
      "欢迎", "<p>" + Escape(session.name) + "，当前角色：<b>" +
                  Label(session.role) + "</b></p><p class=\"muted\">用顶部导航"
                  "进入各功能页。数据已保存在本地 SQLite 文件中。</p>");
  ActivityQuery query;
  query.has_status = true;
  query.status = ActivityStatus::kPublished;
  const auto list = queries_.Search(query);
  std::string rows;
  for (const auto& item : list) {
    rows += "<tr><td>#" + std::to_string(item.id) + "</td><td>" +
            Escape(item.title) + "</td><td>" + FormatTime(item.start_time) +
            "</td><td>" + Escape(item.location) + "</td><td>社团 " +
            std::to_string(queries_.Remaining(item, MemberTag::kClub)) +
            " / 外部 " +
            std::to_string(queries_.Remaining(item, MemberTag::kExternal)) +
            "</td></tr>";
  }
  if (rows.empty()) rows = "<tr><td colspan=\"5\" class=\"empty\">暂无已发布活动</td></tr>";
  content += Section("已发布活动",
                     "<table><tr><th>编号</th><th>名称</th><th>开始时间</th>"
                     "<th>地点</th><th>剩余名额</th></tr>" +
                         rows + "</table>");
  return Page("首页", NavBar(session), content);
}

std::string WebApp::ActivitiesPage(const Session& session,
                                   const std::string& keyword,
                                   const std::string& message) {
  ActivityQuery query;
  query.has_status = true;
  query.status = ActivityStatus::kPublished;
  query.keyword = keyword;
  std::string form = "<form method=\"get\" action=\"/activities\">"
                     "<div class=\"row\"><input name=\"kw\" placeholder=\"关键"
                     "词（名称或地点）\" value=\"" +
                     Escape(keyword) + "\"><button>查询</button></div></form>";
  std::string rows;
  for (const auto& item : queries_.Search(query)) {
    rows += "<tr><td>#" + std::to_string(item.id) + "</td><td>" +
            Escape(item.title) + "</td><td>" + FormatTime(item.start_time) +
            "</td><td>" + Escape(item.location) + "</td><td>" +
            FormatMoney(item.price_cents) + "</td><td>社团 " +
            std::to_string(queries_.Remaining(item, MemberTag::kClub)) +
            " / 外部 " +
            std::to_string(queries_.Remaining(item, MemberTag::kExternal)) +
            "</td><td><form method=\"post\" action=\"/signup\"><input "
            "type=\"hidden\" name=\"id\" value=\"" +
            std::to_string(item.id) +
            "\"><button>报名</button></form></td></tr>";
  }
  if (rows.empty()) {
    rows = "<tr><td colspan=\"7\" class=\"empty\">没有符合条件的活动</td></tr>";
  }
  std::string content = Section("活动查询", form);
  content += Section("结果",
                     "<table><tr><th>编号</th><th>名称</th><th>开始时间</th>"
                     "<th>地点</th><th>票价</th><th>剩余名额</th><th></th></tr>" +
                         rows + "</table>");
  if (!message.empty()) content += "<p class=\"ok\">" + Escape(message) + "</p>";
  return Page("活动查询", NavBar(session), content);
}

std::string WebApp::MinePage(const Session& session,
                             const std::string& message) {
  std::string rows;
  for (const auto& item : registrations_.MyRegistrations(session)) {
    Activity activity;
    std::string title = "活动 #" + std::to_string(item.activity_id);
    if (activity_dao_.FindById(item.activity_id, &activity)) {
      title = activity.title;
    }
    std::string ticket_cell = "-";
    TicketCode ticket;
    if (registrations_.FindTicket(item.id, &ticket)) {
      ticket_cell = Escape(ticket.code) + (ticket.used ? "（已使用）" : "");
    }
    const bool waiting = item.status == RegistrationStatus::kConfirmed &&
                         item.confirm_deadline > 0;
    std::string actions =
        "<form method=\"post\" action=\"/cancel\"><input type=\"hidden\" "
        "name=\"id\" value=\"" +
        std::to_string(item.id) + "\"><button class=\"ghost\">取消</button>"
        "</form>";
    if (waiting) {
      actions += "<form method=\"post\" action=\"/confirm\"><input "
                 "type=\"hidden\" name=\"id\" value=\"" +
                 std::to_string(item.id) +
                 "\"><button>确认候补</button></form>";
    }
    rows += "<tr><td>#" + std::to_string(item.id) + "</td><td>" +
            Escape(title) + "</td><td>" + StatusTag(item.status) +
            "</td><td>" + ticket_cell + "</td><td>" +
            FormatTime(item.joined_at) + "</td><td><div class=\"row\">" +
            actions + "</div></td></tr>";
  }
  if (rows.empty()) {
    rows = "<tr><td colspan=\"6\" class=\"empty\">还没有报名记录</td></tr>";
  }
  std::string content =
      Section("我的报名",
              "<table><tr><th>记录</th><th>活动</th><th>状态</th><th>验证码</th>"
              "<th>报名时间</th><th>操作</th></tr>" +
                  rows + "</table>");
  if (!message.empty()) content += "<p class=\"ok\">" + Escape(message) + "</p>";
  return Page("我的报名", NavBar(session), content);
}

std::string WebApp::PublishPage(const Session& session,
                                const std::string& message) {
  std::string form =
      "<form method=\"post\" action=\"/publish\"><div class=\"form-grid\">"
      "<div class=\"field\"><label>活动名称</label>"
      "<input name=\"title\" placeholder=\"例如 校园音乐节\" required></div>"
      "<div class=\"field\"><label>地点</label>"
      "<input name=\"location\" placeholder=\"例如 方肇周体育馆\" required>"
      "</div>"
      "<div class=\"field\"><label>开始时间</label>"
      "<input name=\"start\" placeholder=\"2026-12-01 19:00\" required></div>"
      "<div class=\"field\"><label>报名截止</label>"
      "<input name=\"deadline\" placeholder=\"2026-11-30 23:59\" required>"
      "</div>"
      "<div class=\"field\"><label>票价（元）</label>"
      "<input name=\"price\" value=\"0\" required></div>"
      "<div class=\"field\"><label>社团名额</label>"
      "<input name=\"quota_club\" value=\"50\" required></div>"
      "<div class=\"field\"><label>外部名额</label>"
      "<input name=\"quota_external\" value=\"20\" required></div>"
      "</div><button>创建草稿</button></form>";
  std::string content = Section("新建活动", form);
  std::string rows;
  for (const auto& item : activities_.ListOwn(session)) {
    std::string actions;
    if (item.status == ActivityStatus::kDraft) {
      actions = "<form method=\"post\" action=\"/submit\"><input "
                "type=\"hidden\" name=\"id\" value=\"" +
                std::to_string(item.id) +
                "\"><button class=\"ghost\">提交审核</button></form>";
    }
    if (item.status != ActivityStatus::kCancelled) {
      actions += "<form method=\"post\" action=\"/cancel-activity\">"
                 "<input type=\"hidden\" name=\"id\" value=\"" +
                 std::to_string(item.id) +
                 "\"><button class=\"danger\">取消活动</button></form>";
    }
    rows += "<tr><td>#" + std::to_string(item.id) + "</td><td>" +
            Escape(item.title) + "</td><td>" + ActivityTag(item.status) +
            "</td><td>" + FormatTime(item.start_time) + "</td><td>" +
            std::string(actions.empty() ? "<span class=\"muted\">—</span>"
                                        : actions) +
            "</td></tr>";
  }
  if (rows.empty()) {
    rows = "<tr><td colspan=\"5\" class=\"empty\">还没有创建活动</td></tr>";
  }
  content += Section(
      "我的活动",
      "<table><tr><th>编号</th><th>名称</th><th>状态</th><th>开始时间</th>"
      "<th>操作</th></tr>" +
          rows + "</table>");
  if (!message.empty()) content += "<p class=\"ok\">" + Escape(message) + "</p>";
  return Page("发布活动", NavBar(session), content);
}

std::string WebApp::ReviewPage(const Session& session,
                               const std::string& message) {
  std::string rows;
  for (const auto& item : activities_.ListPending(session)) {
    rows += "<tr><td>#" + std::to_string(item.id) + "</td><td>" +
            Escape(item.title) + "</td><td>" + Escape(item.location) +
            "</td><td>" + FormatTime(item.start_time) +
            "</td><td><form method=\"post\" action=\"/approve\"><input "
            "type=\"hidden\" name=\"id\" value=\"" +
            std::to_string(item.id) +
            "\"><button>审核发布</button></form></td></tr>";
  }
  if (rows.empty()) {
    rows = "<tr><td colspan=\"5\" class=\"empty\">没有待审核活动</td></tr>";
  }
  std::string content =
      Section("待审核活动",
              "<table><tr><th>编号</th><th>名称</th><th>地点</th>"
              "<th>开始时间</th><th></th></tr>" +
                  rows + "</table>");
  if (!message.empty()) content += "<p class=\"ok\">" + Escape(message) + "</p>";
  return Page("审核", NavBar(session), content);
}

std::string WebApp::AdminPage(const Session& session,
                              const std::string& message) {
  const auto overview = stats_.Summarize();
  char rate[32] = {0};
  std::snprintf(rate, sizeof(rate), "%.0f%%",
                overview.average_checkin_rate * 100);
  std::string summary = "<div class=\"grid kpi\">";
  summary += Kpi("报名总数", std::to_string(overview.total_registrations));
  summary += Kpi("平均签到率", rate);
  summary += Kpi("黑名单人数", std::to_string(overview.blacklisted));
  summary += Kpi("本月活动", std::to_string(overview.published_this_month));
  summary += "</div>";
  std::string blacklist_rows;
  for (const auto& user : stats_.Blacklist()) {
    blacklist_rows += "<tr><td>" + Escape(user.student_no) + "</td><td>" +
                      Escape(user.name) + "</td><td>" +
                      std::to_string(user.absence_count) +
                      "</td><td><form method=\"post\" action=\"/release\">"
                      "<input type=\"hidden\" name=\"id\" value=\"" +
                      std::to_string(user.id) +
                      "\"><button class=\"ghost\">解除</button></form></td></tr>";
  }
  if (blacklist_rows.empty()) {
    blacklist_rows = "<tr><td colspan=\"4\" class=\"empty\">黑名单为空</td></tr>";
  }
  std::string log_rows;
  for (const auto& item : log_.Query(0, std::string(), 0, Now() + 86400)) {
    log_rows += "<tr><td>" + FormatTime(item.created_at) + "</td><td>" +
                std::to_string(item.user_id) + "</td><td>" +
                Escape(item.action) + "</td><td>" + Escape(item.target_type) +
                " #" + std::to_string(item.target_id) + "</td></tr>";
  }
  std::string export_form;
  export_form += "<form method=\"get\" action=\"/export\"><div class=\"row\">"
                 "<input name=\"id\" placeholder=\"活动编号\" required>"
                 "<button class=\"ghost\">导出名单 CSV</button></div></form>";
  ActivityQuery all_query;
  all_query.has_status = false;
  std::string activity_rows;
  int activity_count = 0;
  for (const auto& item : queries_.Search(all_query)) {
    ++activity_count;
    std::string action;
    if (item.status != ActivityStatus::kCancelled) {
      action = "<form method=\"post\" action=\"/cancel-activity\">"
               "<input type=\"hidden\" name=\"id\" value=\"" +
               std::to_string(item.id) +
               "\"><button class=\"danger\">取消活动</button></form>";
    } else {
      action = "<span class=\"muted\">—</span>";
    }
    activity_rows += "<tr><td>#" + std::to_string(item.id) + "</td><td>" +
                     Escape(item.title) + "</td><td>" +
                     ActivityTag(item.status) + "</td><td>" +
                     FormatTime(item.start_time) + "</td><td>" + action +
                     "</td></tr>";
  }
  if (activity_count == 0) {
    activity_rows =
        "<tr><td colspan=\"5\" class=\"empty\">还没有活动</td></tr>";
  }
  std::string content = summary;
  content += Section("黑名单",
                     "<table><tr><th>学号</th><th>姓名</th><th>缺席次数</th>"
                     "<th></th></tr>" +
                         blacklist_rows + "</table>");
  content += Section("活动管理",
                     "<table><tr><th>编号</th><th>名称</th><th>状态</th>"
                     "<th>开始时间</th><th>操作</th></tr>" +
                         activity_rows + "</table>");
  content += Section("导出报名名单", export_form);
  content += Section("操作日志（最近 200 条）",
                     "<table><tr><th>时间</th><th>用户</th><th>动作</th>"
                     "<th>对象</th></tr>" +
                         log_rows + "</table>");
  if (!message.empty()) content += "<p class=\"ok\">" + Escape(message) + "</p>";
  return Page("统计与日志", NavBar(session), content);
}

std::string WebApp::CheckinPage(const Session& session,
                               const std::string& message) {
  std::string content = Section(
      "验票",
      "<form method=\"post\" action=\"/verify\"><div class=\"row\">"
      "<input name=\"code\" placeholder=\"请输入验证码\" required>"
      "<button>核验</button></div></form>");
  if (!message.empty()) content += "<p class=\"ok\">" + Escape(message) + "</p>";
  return Page("验票", NavBar(session), content);
}

std::string WebApp::ExportCsv(const Session& session,
                              const std::map<std::string, std::string>& query) {
  auto it = query.find("id");
  if (it == query.end()) return std::string();
  const std::int64_t id = std::atoll(it->second.c_str());
  // 每次导出使用唯一的临时文件，避免固定路径被抢占或泄漏给其他用户。
  char temp_path[] = "/tmp/ticket_export_XXXXXX";
  const int fd = mkstemp(temp_path);
  if (fd < 0) return std::string();
  close(fd);
  const std::string path = temp_path;
  std::string error;
  if (!stats_.ExportRoster(session, id, path, &error)) {
    std::remove(path.c_str());
    return std::string();
  }
  std::string body;
  std::ifstream in(path.c_str(), std::ios::binary);
  if (in) {
    body.assign((std::istreambuf_iterator<char>(in)),
                std::istreambuf_iterator<char>());
    in.close();
  }
  std::remove(path.c_str());
  return body;
}

Response WebApp::Handle(Request request) {
  const std::string& path = request.path;
  current_path_ = path;
  Session session;
  const bool logged_in = EnsureLoggedIn(request, &session);

  if (path == "/login" && request.method == "POST") {
    auto it_no = request.form.find("student_no");
    auto it_pw = request.form.find("password");
    if (it_no == request.form.end() || it_pw == request.form.end()) {
      Response response;
      response.body = LoginPage("缺少学号或密码");
      return response;
    }
    std::string error;
    if (!auth_.Login(it_no->second, it_pw->second, &session, &error)) {
      Response response;
      response.body = LoginPage(error);
      return response;
    }
    const std::string sid = MakeSalt();
    sessions_[sid] = session;
    Response response = Redirect("/dashboard");
    response.headers.push_back("Set-Cookie: sid=" + sid + "; Path=/; HttpOnly; SameSite=Lax");
    return response;
  }

  if (path == "/register" && request.method == "POST") {
    const std::string student_no = request.form["student_no"];
    const std::string password = request.form["password"];
    const std::string name = request.form["name"];
    const int role = std::atoi(request.form["role"].c_str());
    const int tag = std::atoi(request.form["tag"].c_str());
    const Role roles[] = {Role::kParticipant, Role::kPublisher, Role::kChecker,
                          Role::kAdmin};
    std::string error;
    Session created;
    if (!auth_.Register(student_no, password, name,
                        roles[role >= 1 && role <= 4 ? role - 1 : 0],
                        tag == 1 ? MemberTag::kClub : MemberTag::kExternal,
                        &created, &error)) {
      Response response;
      response.body = LoginPage(error);
      return response;
    }
    const std::string sid = MakeSalt();
    sessions_[sid] = created;
    Response response = Redirect("/dashboard");
    response.headers.push_back("Set-Cookie: sid=" + sid + "; Path=/; HttpOnly; SameSite=Lax");
    return response;
  }

  if (path == "/logout") {
    sessions_.erase(request.session_id);
    Response response = Redirect("/");
    response.headers.push_back("Set-Cookie: sid=; Path=/; Max-Age=0");
    return response;
  }

  if (!logged_in) {
    Response response;
    response.body = LoginPage(std::string());
    return response;
  }

  Response response;
  if (path == "/signup" && request.method == "POST") {
    Registration record;
    std::string error;
    std::string message;
    const std::int64_t id = std::atoll(request.form["id"].c_str());
    if (registrations_.Signup(session, id, &record, &error)) {
      message = "报名成功，状态：" + Label(record.status);
      if (record.queue_no > 0) {
        message += "，候补第 " + std::to_string(record.queue_no) + " 位";
      }
    } else {
      message = "报名失败：" + error;
    }
    response.body = ActivitiesPage(session, std::string(), message);
    return response;
  }

  if (path == "/cancel" && request.method == "POST") {
    std::string error;
    std::string message = "已取消报名，名额已释放";
    const std::int64_t id = std::atoll(request.form["id"].c_str());
    if (!registrations_.Cancel(session, id, &error)) {
      message = "取消失败：" + error;
    }
    response.body = MinePage(session, message);
    return response;
  }

  if (path == "/confirm" && request.method == "POST") {
    std::string error;
    std::string message = "候补已确认";
    const std::int64_t id = std::atoll(request.form["id"].c_str());
    if (!registrations_.ConfirmWaiting(session, id, &error)) {
      message = "确认失败：" + error;
    }
    response.body = MinePage(session, message);
    return response;
  }

  if (path == "/publish" && request.method == "POST") {
    Activity activity;
    activity.title = request.form["title"];
    activity.location = request.form["location"];
    activity.description = "由 Web 界面创建";
    activity.price_cents = std::atoll(request.form["price"].c_str()) * 100;
    activity.quota_club = std::atoi(request.form["quota_club"].c_str());
    activity.quota_external = std::atoi(request.form["quota_external"].c_str());
    ParseTime(request.form["start"], &activity.start_time);
    ParseTime(request.form["deadline"], &activity.signup_deadline);
    std::string error;
    std::string message = "已创建草稿";
    if (!activities_.Create(session, &activity, &error)) {
      message = "创建失败：" + error;
    }
    response.body = PublishPage(session, message);
    return response;
  }

  if (path == "/submit" && request.method == "POST") {
    std::string error;
    std::string message = "已提交审核";
    const std::int64_t id = std::atoll(request.form["id"].c_str());
    if (!activities_.SubmitForReview(session, id, &error)) {
      message = "提交失败：" + error;
    }
    response.body = PublishPage(session, message);
    return response;
  }

  if (path == "/approve" && request.method == "POST") {
    std::string error;
    std::string message = "已审核发布";
    const std::int64_t id = std::atoll(request.form["id"].c_str());
    if (!activities_.Approve(session, id, &error)) {
      message = "审核失败：" + error;
    }
    response.body = ReviewPage(session, message);
    return response;
  }

  if (path == "/release" && request.method == "POST") {
    std::string error;
    std::string message = "已解除黑名单";
    const std::int64_t id = std::atoll(request.form["id"].c_str());
    if (!stats_.Release(id, &error)) {
      message = "解除失败：" + error;
    }
    response.body = AdminPage(session, message);
    return response;
  }

  if (path == "/cancel-activity" && request.method == "POST") {
    std::string error;
    std::string message = "活动已取消，页面不再展示";
    const std::int64_t id = std::atoll(request.form["id"].c_str());
    if (!activities_.Cancel(session, id, &error)) {
      message = "取消失败：" + error;
    }
    response.body = AdminPage(session, message);
    return response;
  }

  if (path == "/verify" && request.method == "POST") {
    const auto result = checkin_.Verify(session, request.form["code"]);
    response.body = CheckinPage(session, result.message);
    return response;
  }

  if (path == "/export") {
    const std::string csv = ExportCsv(session, request.query);
    response.content_type = "text/csv; charset=utf-8";
    response.headers.push_back(
        "Content-Disposition: attachment; filename=roster.csv");
    response.body = csv.empty() ? "导出失败或无权导出\n" : csv;
    return response;
  }

  if (path == "/" || path == "/index.html") {
    response.body = LoginPage(std::string());
    return response;
  }
  if (path == "/dashboard") {
    response.body = DashboardPage(session);
    return response;
  }
  if (path == "/activities") {
    auto it = request.query.find("kw");
    response.body =
        ActivitiesPage(session, it == request.query.end() ? "" : it->second,
                       std::string());
    return response;
  }
  if (path == "/mine") {
    response.body = MinePage(session, std::string());
    return response;
  }
  if (path == "/publish") {
    response.body = PublishPage(session, std::string());
    return response;
  }
  if (path == "/review") {
    response.body = ReviewPage(session, std::string());
    return response;
  }
  if (path == "/admin") {
    response.body = AdminPage(session, std::string());
    return response;
  }
  if (path == "/checkin") {
    response.body = CheckinPage(session, std::string());
    return response;
  }
  response.status = 404;
  response.body = Page("未找到", NavBar(session), "<p>页面不存在</p>");
  return response;
}

std::string BuildHttp(const Response& response) {
  std::string header = "HTTP/1.1 " + std::to_string(response.status) + " " +
                       StatusText(response.status) + "\r\n";
  header += "Content-Type: " + response.content_type + "\r\n";
  header += "Content-Length: " + std::to_string(response.body.size()) + "\r\n";
  header += "Connection: close\r\n";
  for (const auto& line : response.headers) header += line + "\r\n";
  header += "\r\n";
  return header + response.body;
}

bool ReadRequest(int client, Request* request) {
  std::string data;
  char buffer[4096];
  std::size_t content_length = 0;
  bool header_done = false;
  while (true) {
    const ssize_t n = recv(client, buffer, sizeof(buffer), 0);
    if (n <= 0) break;
    data.append(buffer, static_cast<std::size_t>(n));
    const std::size_t pos = data.find("\r\n\r\n");
    if (pos != std::string::npos) {
      header_done = true;
      const std::string head = data.substr(0, pos);
      const std::size_t cl = head.find("Content-Length:");
      if (cl != std::string::npos) {
        content_length =
            static_cast<std::size_t>(std::atoll(head.c_str() + cl + 15));
      }
      if (data.size() >= pos + 4 + content_length) break;
    }
    if (data.size() > 1024 * 1024) break;
  }
  if (!header_done) return false;
  const std::size_t pos = data.find("\r\n\r\n");
  const std::string head = data.substr(0, pos);
  const std::string body = data.substr(pos + 4);
  std::stringstream stream(head);
  std::string line;
  std::getline(stream, line);
  std::stringstream first(line);
  std::string target;
  first >> request->method >> target;
  const std::size_t question = target.find('?');
  if (question == std::string::npos) {
    request->path = target;
  } else {
    request->path = target.substr(0, question);
    request->query = ParsePairs(target.substr(question + 1));
  }
  while (std::getline(stream, line)) {
    if (line.rfind("Cookie:", 0) == 0) {
      const std::string cookie = line.substr(7);
      const std::size_t sid = cookie.find("sid=");
      if (sid != std::string::npos) {
        std::string value = cookie.substr(sid + 4);
        const std::size_t stop = value.find_first_of("; \t\r\n");
        if (stop != std::string::npos) value.resize(stop);
        request->session_id = value;
      }
    }
  }
  if (request->method == "POST") request->form = ParsePairs(body);
  return true;
}

}  // namespace

int RunWeb(const std::string& db_path, bool seed, int port) {
  WebApp app(db_path, port);
  std::string error;
  if (!app.Boot(&error)) {
    std::fprintf(stderr, "打开数据库失败：%s\n", error.c_str());
    return 1;
  }
  if (seed) app.Seed();
  const int server = socket(AF_INET, SOCK_STREAM, 0);
  if (server < 0) {
    std::fprintf(stderr, "创建 socket 失败\n");
    return 1;
  }
  int reuse = 1;
  setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = htons(static_cast<std::uint16_t>(port));
  if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) <
      0) {
    std::fprintf(stderr, "端口 %d 被占用或不可用\n", port);
    close(server);
    return 1;
  }
  if (listen(server, 16) < 0) {
    std::fprintf(stderr, "监听失败\n");
    close(server);
    return 1;
  }
  std::printf("Web 界面已启动：http://127.0.0.1:%d\n按 Ctrl+C 结束\n", port);
  std::fflush(stdout);
  while (true) {
    const int client = accept(server, nullptr, nullptr);
    if (client < 0) {
      if (errno == EINTR) continue;
      break;
    }
    Request request;
    if (ReadRequest(client, &request)) {
      const Response response = app.Handle(request);
      const std::string http = BuildHttp(response);
      std::size_t sent = 0;
      while (sent < http.size()) {
        const ssize_t n =
            send(client, http.c_str() + sent, http.size() - sent, 0);
        if (n <= 0) break;
        sent += static_cast<std::size_t>(n);
      }
    }
    close(client);
  }
  close(server);
  return 0;
}

}  // namespace ticket
