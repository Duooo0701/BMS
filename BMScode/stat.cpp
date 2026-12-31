// stat.cpp —— 统计查询：借阅排行 Top N、超期未还清单、基本统计（计数/最大/最小/平均）
// 对应设计报告 2.4 统计查询模块（stat.cpp）、3.4（三）排序与统计
#include "stat.h"
#include "borrow.h"

// ---------------- 子菜单 ----------------
void statMenu() {
    while (true) {
        std::cout << "\n========== 统计查询 ==========\n";
        std::cout << "1. 图书借阅排行 Top N\n";
        std::cout << "2. 超期未还清单\n";
        std::cout << "3. 基本统计\n";
        std::cout << "0. 返回上级\n";
        int c = readMenuChoice("请选择操作（1-3，0 返回上级）：", 3);
        if (c < 0) continue;
        if (c == 0) { std::cout << "已返回上级菜单。\n"; return; }
        switch (c) {
            case 1: statTopN(); break;
            case 2: statOverdueList(); break;
            case 3: statBasic(); break;
        }
        pauseScreen();
        if (g_eof) return;
    }
}

// ---------------- 按状态计数 ----------------
int countByStatus(int status) {
    int cnt = 0;
    for (int i = 0; i < borrowCount; ++i)
        if (borrows[i].status == status) ++cnt;
    return cnt;
}

// ---------------- 借阅排行 Top N ----------------
// 以借阅次数为键降序，次数相同按 ISBN 升序，排序在下标索引数组上完成
void statTopN() {
    if (bookCount == 0) { std::cout << "当前没有图书记录，无法统计排行。\n"; return; }

    int n = 0;
    char msg[128];
    std::sprintf(msg, "错误：N 应为 1 到 %d 的整数，请重新输入。", bookCount);
    char prompt[80];
    std::sprintf(prompt, "请输入 N（1-%d）：", bookCount);
    if (!readIntRange(prompt, msg, 1, bookCount, &n)) return;

    static int idx[MAX_BOOK];
    for (int i = 0; i < bookCount; ++i) idx[i] = i;
    // 选择排序：借阅次数降序，次数相同按 ISBN 升序
    for (int i = 0; i < bookCount - 1; ++i) {
        int best = i;
        for (int j = i + 1; j < bookCount; ++j) {
            const Book& a = books[idx[j]];
            const Book& b = books[idx[best]];
            bool better = false;
            if (a.borrowTimes != b.borrowTimes) better = a.borrowTimes > b.borrowTimes;
            else better = strcmp(a.isbn, b.isbn) < 0;
            if (better) best = j;
        }
        if (best != i) { int t = idx[i]; idx[i] = idx[best]; idx[best] = t; }
    }

    std::cout << "图书借阅排行 Top " << n << "：\n";
    std::printf("%-6s %-15s %-24s %-12s %8s\n", "名次", "ISBN", "书名", "作者", "借阅次数");
    for (int i = 0; i < n; ++i) {
        const Book& b = books[idx[i]];
        std::printf("%-6d %-15s %-24s %-12s %8d\n", i + 1, b.isbn, b.title, b.author, b.borrowTimes);
    }
}

// ---------------- 超期未还清单 ----------------
void statOverdueList() {
    Date now = today();
    static int hit[MAX_BORROW];
    int cnt = 0;
    int totalDays = 0;
    double totalFine = 0.0;

    for (int i = 0; i < borrowCount; ++i) {
        const Borrow& b = borrows[i];
        if (b.returnDate.year != 0) continue;                   // 已归还
        if (overdueDays(b.dueDate, now) <= 0) continue;         // 未到期
        hit[cnt++] = i;
        totalDays += overdueDays(b.dueDate, now);
        totalFine += calcFine(overdueDays(b.dueDate, now));
    }

    std::cout << "超期未还清单（共 " << cnt << " 条）：";
    if (cnt == 0) { std::cout << "当前没有超期未还记录。\n"; return; }
    std::cout << "\n";
    std::printf("%-8s %-14s %-12s %-15s %-24s %-12s %8s %8s\n",
                "记录号", "学号", "姓名", "ISBN", "书名", "应还日期", "超期天数", "预计罚款");

    for (int k = 0; k < cnt; ++k) {
        const Borrow& b = borrows[hit[k]];
        int ri = findReaderById(b.readerId);
        const char* name = (ri >= 0) ? readers[ri].name : "（已删除）";
        int bi = findBookByIsbn(b.isbn);
        const char* title = (bi >= 0) ? books[bi].title : "（已删除）";
        char due[16];
        formatDate(b.dueDate, due);
        int days = overdueDays(b.dueDate, now);
        std::printf("%-8d %-14s %-12s %-15s %-24s %-12s %8d %8.2f\n",
                    b.recordId, b.readerId, name, b.isbn, title, due, days, calcFine(days));
    }
    std::printf("合计：%d 条记录，超期共 %d 天，合计罚款 %.2f 元。\n", cnt, totalDays, totalFine);
}

// ---------------- 基本统计 ----------------
// 一次线性扫描同时求计数、最大值、最小值、总和，平均值 = 总和 / 图书总数
void statBasic() {
    int n = bookCount;
    int sum = 0, mx = 0, mn = 0;
    for (int i = 0; i < n; ++i) {
        int t = books[i].borrowTimes;
        sum += t;
        if (i == 0 || t > mx) mx = t;
        if (i == 0 || t < mn) mn = t;
    }
    int c0 = countByStatus(STATUS_BORROWING);
    int c1 = countByStatus(STATUS_RETURNED);
    int c2 = countByStatus(STATUS_OVERDUE);
    int overdueReaders = 0;
    for (int i = 0; i < readerCount; ++i) if (readers[i].overdue) ++overdueReaders;

    std::cout << "\n========== 基本统计 ==========\n";
    std::cout << "【计数】图书总数：" << n << " 本；读者总数：" << readerCount << " 名；借阅记录：" << borrowCount << " 条"
              << "（在借 " << c0 << " 条，已还 " << c1 << " 条，超期 " << c2 << " 条）\n";
    if (n > 0) {
        std::cout << "【最大/最小】单本图书借阅次数最大值：" << mx << "，最小值：" << mn << "\n";
        std::cout << "【平均】平均每本图书借阅次数：" << std::fixed << std::setprecision(1)
                  << (double)sum / n << "（借阅次数总和 " << sum << " / 图书总数 " << n << "）\n";
    } else {
        std::cout << "【最大/最小/平均】当前没有图书记录，无法计算借阅次数统计。\n";
    }
    std::cout << "【超期】存在超期未还的读者：" << overdueReaders << " 名\n";
}
