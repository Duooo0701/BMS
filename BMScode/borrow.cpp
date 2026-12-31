// borrow.cpp —— 借阅管理：借书、还书、续借、记录查询、超期判断与刷新
// 对应设计报告 2.3 借阅管理模块（borrow.cpp）、图 3-1 借书流程、图 3-2 还书与超期罚款流程
#include "borrow.h"
#include "book.h"
#include "reader.h"

// ---------------- 内部辅助：表格输出 ----------------
static const char* statusText(int status) {
    if (status == STATUS_BORROWING) return "在借";
    if (status == STATUS_RETURNED)  return "已还";
    if (status == STATUS_OVERDUE)   return "超期";
    return "未知";
}

static void printBorrowHeader() {
    std::printf("%-8s %-14s %-15s %-12s %-12s %-12s %-8s %8s\n",
                "记录号", "学号", "ISBN", "借出日期", "应还日期", "归还日期", "状态", "罚款");
}

static void printBorrowRow(const Borrow& b) {
    char d1[16], d2[16], d3[16];
    formatDate(b.borrowDate, d1);
    formatDate(b.dueDate, d2);
    formatDate(b.returnDate, d3);
    std::printf("%-8d %-14s %-15s %-12s %-12s %-12s %-8s %8.2f\n",
                b.recordId, b.readerId, b.isbn, d1, d2, d3, statusText(b.status), b.fine);
}

// ---------------- 子菜单 ----------------
void borrowMenu() {
    while (true) {
        std::cout << "\n========== 借阅管理 ==========\n";
        std::cout << "1. 借书\n";
        std::cout << "2. 还书\n";
        std::cout << "3. 续借\n";
        std::cout << "4. 借阅记录查询\n";
        std::cout << "5. 超期判断/刷新\n";
        std::cout << "0. 返回上级\n";
        int c = readMenuChoice("请选择操作（1-5，0 返回上级）：", 5);
        if (c < 0) continue;
        if (c == 0) { std::cout << "已返回上级菜单。\n"; return; }
        switch (c) {
            case 1: borrowBook(); break;
            case 2: returnBook(); break;
            case 3: renewBook(); break;
            case 4: borrowQuery(); break;
            case 5: {
                refreshOverdue();
                int cnt = 0;
                for (int i = 0; i < borrowCount; ++i)
                    if (borrows[i].returnDate.year == 0 && borrows[i].status == STATUS_OVERDUE) ++cnt;
                std::cout << "超期状态已刷新：当前超期未还记录 " << cnt << " 条。\n";
                break;
            }
        }
        pauseScreen();
        if (g_eof) return;
    }
}

// ---------------- 借书 ----------------
// 四道校验：读者存在 → 图书存在且可借库存 > 0 → 未达最大借阅数 → 无超期未还。
// 前两道不通过时提示并重输（最多 3 次）；后两道不通过时提示原因并返回菜单。
void borrowBook() {
    if (borrowCount >= MAX_BORROW) {
        std::cout << "错误：容量已满，请调整 MAX_* 常量后重新编译。\n";
        return;
    }

    // 第一道：读者存在
    char sid[20];
    bool ok = false;
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << "请输入学号（12 位数字）：" << std::flush;
        char buf[64];
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return;
        if (!got || !validStudentId(buf)) {
            std::cout << "错误：学号应为 12 位数字，请重新输入。\n";
            continue;
        }
        if (findReaderById(buf) < 0) {
            std::cout << "错误：未找到该读者，请重新输入。\n";
            continue;
        }
        strcpy(sid, buf);
        ok = true;
        break;
    }
    if (!ok) { std::cout << "已取消，返回借阅管理菜单。\n"; return; }

    // 第二道：图书存在（可借库存随后判断）
    char isbn[20];
    ok = false;
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << "请输入 ISBN（13 位数字）：" << std::flush;
        char buf[64], norm[32];
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return;
        if (!got) { std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n"; continue; }
        normalizeIsbn(buf, norm);
        if (!validIsbn(norm)) { std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n"; continue; }
        if (findBookByIsbn(norm) < 0) {
            std::cout << "错误：未找到该图书，请重新输入。\n";
            continue;
        }
        strcpy(isbn, norm);
        ok = true;
        break;
    }
    if (!ok) { std::cout << "已取消，返回借阅管理菜单。\n"; return; }

    int ri = findReaderById(sid);
    int bi = findBookByIsbn(isbn);

    if (books[bi].availStock <= 0) {
        std::cout << "错误：可借库存为 0，无法借出。\n";
        return;
    }
    if (!readerCanBorrow(ri)) {
        std::cout << "错误：已达最大借阅数（" << readers[ri].maxBorrow << " 本），无法借出。\n";
        return;
    }
    if (readerHasOverdue(ri)) {
        std::cout << "错误：存在超期未还，请先归还。\n";
        return;
    }

    // 四道校验全部通过后一次性写入记录与派生字段
    Borrow rec;
    std::memset(&rec, 0, sizeof(rec));
    rec.recordId = genRecordId();
    strcpy(rec.readerId, sid);
    strcpy(rec.isbn, isbn);
    rec.borrowDate = today();
    rec.dueDate = dateAdd(rec.borrowDate, LOAN_DAYS);
    rec.returnDate.year = 0; rec.returnDate.month = 0; rec.returnDate.day = 0;
    rec.status = STATUS_BORROWING;
    rec.fine = 0.0;
    rec.renewCount = 0;

    borrows[borrowCount++] = rec;
    books[bi].availStock--;
    books[bi].borrowTimes++;
    readers[ri].borrowed++;
    g_dirty = true;

    char s1[16], s2[16];
    formatDate(rec.borrowDate, s1);
    formatDate(rec.dueDate, s2);
    std::cout << "借书成功。记录号=" << rec.recordId << "，借出日期=" << s1 << "，应还日期=" << s2 << "。\n";
}

// ---------------- 还书 ----------------
// 定位记录 → 计算超期天数与罚款 → 回写记录 → 回补库存与已借数量
void returnBook() {
    if (borrowCount == 0) { std::cout << "当前没有借阅记录。\n"; return; }

    std::cout << "\n------ 还书 ------\n";
    std::cout << "1. 按记录号归还\n";
    std::cout << "2. 按学号 + ISBN 归还\n";
    std::cout << "0. 返回\n";
    int c = readMenuChoice("请选择操作（1-2，0 返回）：", 2);
    if (c <= 0) return;

    int idx = -1;
    if (c == 1) {
        int rid = 0;
        if (!readRecordId("请输入借阅记录号：", &rid)) return;
        idx = findBorrowById(rid);
    } else {
        for (int tries = 0; tries < MAX_RETRY && idx < 0; ++tries) {
            char sid[20], isbn[20], buf[64], norm[32];
            std::cout << "请输入学号（12 位数字）：" << std::flush;
            bool got = readLine(buf, sizeof(buf));
            if (!got && g_eof) return;
            if (!got || !validStudentId(buf)) {
                std::cout << "错误：学号应为 12 位数字，请重新输入。\n";
                continue;
            }
            strcpy(sid, buf);

            std::cout << "请输入 ISBN（13 位数字）：" << std::flush;
            got = readLine(buf, sizeof(buf));
            if (!got && g_eof) return;
            if (!got) { std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n"; continue; }
            normalizeIsbn(buf, norm);
            if (!validIsbn(norm)) { std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n"; continue; }
            strcpy(isbn, norm);

            for (int i = 0; i < borrowCount; ++i) {
                if (borrows[i].returnDate.year == 0 &&
                    strcmp(borrows[i].readerId, sid) == 0 &&
                    strcmp(borrows[i].isbn, isbn) == 0) {
                    idx = i;
                    break;
                }
            }
            if (idx < 0) std::cout << "错误：未找到该读者借阅该图书的在借记录，请重新输入。\n";
        }
        if (idx < 0) { std::cout << "已取消，返回借阅管理菜单。\n"; return; }
    }

    if (idx < 0) { std::cout << "错误：未找到该借阅记录。\n"; return; }
    Borrow& r = borrows[idx];
    if (r.returnDate.year != 0) { std::cout << "错误：该记录已归还。\n"; return; }

    Date now = today();
    int over = overdueDays(r.dueDate, now);
    r.returnDate = now;
    r.fine = calcFine(over);
    r.status = (over > 0) ? STATUS_OVERDUE : STATUS_RETURNED;

    int bi = findBookByIsbn(r.isbn);
    if (bi >= 0 && books[bi].availStock < books[bi].totalStock) books[bi].availStock++;
    int ri = findReaderById(r.readerId);
    if (ri >= 0 && readers[ri].borrowed > 0) readers[ri].borrowed--;

    refreshOverdue();
    g_dirty = true;
    std::printf("还书成功，超期 %d 天，应缴罚款 %.2f 元。\n", over, r.fine);
}

// ---------------- 续借（可选） ----------------
void renewBook() {
    if (borrowCount == 0) { std::cout << "当前没有借阅记录。\n"; return; }
    int rid = 0;
    if (!readRecordId("请输入要续借的记录号：", &rid)) return;
    int idx = findBorrowById(rid);
    if (idx < 0) { std::cout << "错误：未找到该借阅记录。\n"; return; }

    Borrow& r = borrows[idx];
    if (r.status != STATUS_BORROWING || isOverdue(r.dueDate, today())) {
        std::cout << "错误：该记录已超期或不是在借状态，无法续借。\n";
        return;
    }
    if (r.renewCount >= 1) {
        std::cout << "错误：该记录已续借过，不能再次续借。\n";
        return;
    }
    r.dueDate = dateAdd(r.dueDate, RENEW_DAYS);
    r.renewCount++;
    g_dirty = true;
    char s[16];
    formatDate(r.dueDate, s);
    std::cout << "续借成功，应还日期延长 " << RENEW_DAYS << " 天至 " << s << "。\n";
}

// ---------------- 借阅记录查询 ----------------
void borrowQuery() {
    std::cout << "\n------ 借阅记录查询 ------\n";
    std::cout << "1. 按学号查询\n";
    std::cout << "2. 按 ISBN 查询\n";
    std::cout << "3. 按状态查询\n";
    std::cout << "4. 查询全部记录\n";
    std::cout << "0. 返回\n";
    int c = readMenuChoice("请选择操作（1-4，0 返回）：", 4);
    if (c <= 0) return;

    static int hit[MAX_BORROW];
    int cnt = 0;
    char key[32];
    key[0] = '\0';
    int st = -1;

    if (c == 1) {
        if (!readStudentId("请输入学号（12 位数字）：", key)) return;
    } else if (c == 2) {
        if (!readIsbn("请输入 ISBN（13 位数字）：", key)) return;
    } else if (c == 3) {
        std::cout << "状态说明：0 在借 / 1 已还 / 2 超期\n";
        if (!readIntRange("请输入状态（0-2）：", "错误：状态应为 0、1 或 2，请重新输入。", 0, 2, &st)) return;
    }

    for (int i = 0; i < borrowCount; ++i) {
        const Borrow& b = borrows[i];
        if (c == 1 && strcmp(b.readerId, key) != 0) continue;
        if (c == 2 && strcmp(b.isbn, key) != 0) continue;
        if (c == 3 && b.status != st) continue;
        hit[cnt++] = i;
    }

    std::cout << "查询结果（共 " << cnt << " 条）：";
    if (cnt == 0) { std::cout << "没有符合条件的借阅记录。\n"; return; }
    std::cout << "\n";
    printBorrowHeader();
    for (int i = 0; i < cnt; ++i) printBorrowRow(borrows[hit[i]]);
}

// ---------------- 超期判断与刷新 ----------------
bool isOverdue(Date due, Date today) {
    return dateToDays(today) - dateToDays(due) > 0;
}

// 未归还记录：按当天日期刷新为「在借」或「超期」；已归还记录保留历史状态
void refreshOverdue() {
    Date now = today();
    for (int i = 0; i < borrowCount; ++i) {
        Borrow& r = borrows[i];
        if (r.returnDate.year != 0) continue;
        r.status = isOverdue(r.dueDate, now) ? STATUS_OVERDUE : STATUS_BORROWING;
    }
    for (int i = 0; i < readerCount; ++i) {
        bool od = false;
        for (int j = 0; j < borrowCount; ++j) {
            if (borrows[j].returnDate.year == 0 &&
                borrows[j].status == STATUS_OVERDUE &&
                strcmp(borrows[j].readerId, readers[i].id) == 0) {
                od = true;
                break;
            }
        }
        readers[i].overdue = od;
    }
}

int genRecordId() {
    return g_nextRecordId++;
}
