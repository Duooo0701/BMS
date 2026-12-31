// main.cpp —— 主控：启动加载、角色登录、主菜单循环、按角色分派、退出自动保存
// 对应设计报告 1.4 运行流程与菜单层次、表 1-4 菜单层次、5.2 编译与运行约定
#include "common.h"
#include "book.h"
#include "reader.h"
#include "borrow.h"
#include "stat.h"
#include "sys.h"

static char g_currentReaderId[20] = "";      // 读者角色登录后的学号

int  login();
void menuRoot();
void menuLibrarian();
void menuReader();
void menuSysAdmin();
bool dispatch(int role, int choice);

// ---------------- 读者角色的只读查询 ----------------
static void showMyBorrows(const char* id) {
    static int hit[MAX_BORROW];
    int cnt = 0;
    for (int i = 0; i < borrowCount; ++i)
        if (strcmp(borrows[i].readerId, id) == 0) hit[cnt++] = i;

    std::cout << "我的借阅记录（共 " << cnt << " 条）：";
    if (cnt == 0) { std::cout << "暂无借阅记录。\n"; return; }
    std::cout << "\n";
    std::printf("%-8s %-15s %-24s %-12s %-12s %-12s %-8s %8s\n",
                "记录号", "ISBN", "书名", "借出日期", "应还日期", "归还日期", "状态", "罚款");
    for (int k = 0; k < cnt; ++k) {
        const Borrow& b = borrows[hit[k]];
        int bi = findBookByIsbn(b.isbn);
        char d1[16], d2[16], d3[16];
        formatDate(b.borrowDate, d1);
        formatDate(b.dueDate, d2);
        formatDate(b.returnDate, d3);
        const char* st = (b.status == STATUS_BORROWING) ? "在借" : (b.status == STATUS_RETURNED ? "已还" : "超期");
        std::printf("%-8d %-15s %-24s %-12s %-12s %-12s %-8s %8.2f\n",
                    b.recordId, b.isbn, bi >= 0 ? books[bi].title : "（已删除）", d1, d2, d3, st, b.fine);
    }
}

static void showMyOverdue(const char* id) {
    Date now = today();
    int cnt = 0;
    double total = 0.0;
    std::cout << "我的超期与罚款明细：";
    for (int i = 0; i < borrowCount; ++i) {
        const Borrow& b = borrows[i];
        if (strcmp(b.readerId, id) != 0) continue;
        if (b.returnDate.year != 0) continue;
        int days = overdueDays(b.dueDate, now);
        if (days <= 0) continue;
        if (cnt == 0) {
            std::cout << "\n";
            std::printf("%-8s %-15s %-24s %-12s %8s %8s\n", "记录号", "ISBN", "书名", "应还日期", "超期天数", "应缴罚款");
        }
        ++cnt;
        int bi = findBookByIsbn(b.isbn);
        char due[16];
        formatDate(b.dueDate, due);
        double fine = calcFine(days);
        total += fine;
        std::printf("%-8d %-15s %-24s %-12s %8d %8.2f\n",
                    b.recordId, b.isbn, bi >= 0 ? books[bi].title : "（已删除）", due, days, fine);
    }
    if (cnt == 0) std::cout << "当前没有超期未还记录。\n";
    else std::printf("合计：%d 条超期未还，应缴罚款 %.2f 元。\n", cnt, total);
}

// ---------------- 登录（第 0 级菜单） ----------------
// 返回值：1 图书管理员 / 2 读者 / 3 系统管理员 / 0 退出系统 / -1 取消或校验失败返回登录界面
int login() {
    std::cout << "\n================ 图书管理系统 ================\n";
    std::cout << "1. 图书管理员\n";
    std::cout << "2. 读者\n";
    std::cout << "3. 系统管理员\n";
    std::cout << "0. 退出系统\n";
    int c = readMenuChoice("请选择角色（1-3，0 退出系统）：", 3);
    if (c < 0) return -1;
    if (c == 0) return 0;

    if (c == 1) {
        std::cout << "欢迎，图书管理员！\n";
        return 1;
    }

    if (c == 2) {
        char id[20];
        bool ok = false;
        for (int tries = 0; tries < MAX_RETRY; ++tries) {
            std::cout << "请输入学号（12 位数字）：" << std::flush;
            char buf[64];
            bool got = readLine(buf, sizeof(buf));
            if (!got && g_eof) return 0;
            if (!got || !validStudentId(buf)) {
                std::cout << "错误：学号应为 12 位数字，请重新输入。\n";
                continue;
            }
            if (findReaderById(buf) < 0) {
                std::cout << "错误：未找到该读者，请重新输入。\n";
                continue;
            }
            strcpy(id, buf);
            ok = true;
            break;
        }
        if (!ok) { std::cout << "已取消，返回登录界面。\n"; return -1; }
        strcpy(g_currentReaderId, id);
        int idx = findReaderById(id);
        std::cout << "欢迎，" << readers[idx].name << "（" << id << "）！\n";
        return 2;
    }

    // 系统管理员：口令校验，最多 3 次
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << (tries == 0 ? "请输入系统管理员口令：" : "请重新输入系统管理员口令：") << std::flush;
        char buf[64];
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return 0;
        if (got && strcmp(buf, g_adminPwd) == 0) {
            std::cout << "欢迎，系统管理员！\n";
            return 3;
        }
        std::cout << "错误：口令不正确。\n";
    }
    std::cout << "口令错误次数过多，已取消，返回登录界面。\n";
    return -1;
}

// ---------------- 主控循环 ----------------
void menuRoot() {
    while (true) {
        int r = login();
        if (r == 0) return;
        if (r == -1) continue;
        if (r == 1) menuLibrarian();
        else if (r == 2) menuReader();
        else if (r == 3) menuSysAdmin();
        if (g_eof) return;
    }
}

void menuLibrarian() {
    while (true) {
        std::cout << "\n========== 图书管理员主菜单 ==========\n";
        std::cout << "1. 图书管理\n";
        std::cout << "2. 读者管理\n";
        std::cout << "3. 借阅管理\n";
        std::cout << "4. 统计查询\n";
        std::cout << "5. 手动保存\n";
        std::cout << "0. 返回登录\n";
        int c = readMenuChoice("请选择操作（1-5，0 返回登录）：", 5);
        if (c < 0) continue;
        if (c == 0) { std::cout << "已返回登录界面。\n"; return; }
        dispatch(1, c);
        if (g_eof) return;
    }
}

void menuReader() {
    while (true) {
        int idx = findReaderById(g_currentReaderId);
        std::cout << "\n========== 读者主菜单 ==========\n";
        if (idx >= 0)
            std::cout << "当前读者：" << readers[idx].name << "（" << g_currentReaderId << "），已借 "
                      << readers[idx].borrowed << " 本，最大借阅数 " << readers[idx].maxBorrow
                      << "，超期：" << (readers[idx].overdue ? "是" : "否") << "\n";
        std::cout << "1. 我的借阅记录\n";
        std::cout << "2. 我的超期与罚款\n";
        std::cout << "0. 返回登录\n";
        int c = readMenuChoice("请选择操作（1-2，0 返回登录）：", 2);
        if (c < 0) continue;
        if (c == 0) { std::cout << "已返回登录界面。\n"; return; }
        dispatch(2, c);
        if (g_eof) return;
    }
}

void menuSysAdmin() {
    sysMenu();                  // 口令校验在 login() 中完成
}

// ---------------- 按角色分派 ----------------
bool dispatch(int role, int choice) {
    if (role == 1) {
        switch (choice) {
            case 1: bookMenu(); break;
            case 2: readerMenu(); break;
            case 3: borrowMenu(); break;
            case 4: statMenu(); break;
            case 5: saveAll(); pauseScreen(); break;
            default: break;
        }
        return true;
    }
    if (role == 2) {
        switch (choice) {
            case 1: showMyBorrows(g_currentReaderId); pauseScreen(); break;
            case 2: showMyOverdue(g_currentReaderId); pauseScreen(); break;
            default: break;
        }
        return true;
    }
    return false;
}

// ---------------- 入口 ----------------
int main() {
    initConsole();              // 先统一控制台中文编码，再输出任何提示
    loadAll();                  // 启动：加载三文件、刷新超期状态、重建记录号发生器
    menuRoot();                 // 登录 → 按角色进入主菜单 → 返回登录或退出
    if (g_dirty) saveAll();     // 退出唯一路径：有改动必须落盘
    std::cout << "系统已退出，谢谢使用。\n";
    return 0;
}
