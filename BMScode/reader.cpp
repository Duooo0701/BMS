// reader.cpp —— 读者管理：新增、修改、删除（含未归还校验）、查找、列表、可借额度与超期标记
// 对应设计报告 2.2 读者管理模块（reader.cpp）
#include "reader.h"

static void printReaderHeader() {
    std::printf("%-14s %-12s %-16s %8s %8s %8s\n",
                "学号", "姓名", "班级", "已借数量", "最大借阅", "是否超期");
}

static void printReaderRow(const Reader& r) {
    std::printf("%-14s %-12s %-16s %8d %8d %8s\n",
                r.id, r.name, r.clazz, r.borrowed, r.maxBorrow, r.overdue ? "是" : "否");
}

// 提示并读取已存在的学号：格式（12 位）与存在性不通过均重输，最多 3 次
static bool promptExistingId(const char* prompt, char* out) {
    char buf[64];
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        if (!got || !validStudentId(buf)) {
            std::cout << "错误：学号应为 12 位数字，请重新输入。\n";
            continue;
        }
        if (findReaderById(buf) < 0) {
            std::cout << "错误：未找到该读者，请重新输入。\n";
            continue;
        }
        strcpy(out, buf);
        return true;
    }
    std::cout << "已取消，返回读者管理菜单。\n";
    return false;
}

// 提示并读取新学号：格式与重复校验不通过均重输，最多 3 次
static bool promptNewId(const char* prompt, char* out) {
    char buf[64];
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        if (!got || !validStudentId(buf)) {
            std::cout << "错误：学号应为 12 位数字，请重新输入。\n";
            continue;
        }
        if (findReaderById(buf) >= 0) {
            std::cout << "错误：该学号已存在，请重新输入。\n";
            continue;
        }
        strcpy(out, buf);
        return true;
    }
    std::cout << "已取消，返回读者管理菜单。\n";
    return false;
}

// ---------------- 子菜单 ----------------
void readerMenu() {
    while (true) {
        std::cout << "\n========== 读者管理 ==========\n";
        std::cout << "1. 新增读者\n";
        std::cout << "2. 修改读者\n";
        std::cout << "3. 删除读者\n";
        std::cout << "4. 查找读者\n";
        std::cout << "5. 读者列表\n";
        std::cout << "0. 返回上级\n";
        int c = readMenuChoice("请选择操作（1-5，0 返回上级）：", 5);
        if (c < 0) continue;
        if (c == 0) { std::cout << "已返回上级菜单。\n"; return; }
        switch (c) {
            case 1: readerAdd(); break;
            case 2: readerModify(); break;
            case 3: readerDelete(); break;
            case 4: readerFind(); break;
            case 5: readerList(); break;
        }
        pauseScreen();
        if (g_eof) return;
    }
}

// ---------------- 新增读者 ----------------
void readerAdd() {
    if (readerCount >= MAX_READER) {
        std::cout << "错误：容量已满，请调整 MAX_* 常量后重新编译。\n";
        return;
    }
    char id[20];
    if (!promptNewId("请输入学号（12 位数字）：", id)) return;

    Reader r;
    std::memset(&r, 0, sizeof(r));
    strcpy(r.id, id);
    if (!readText("请输入姓名：", "姓名", 19, r.name)) return;
    if (!readText("请输入班级：", "班级", 29, r.clazz)) return;

    int maxBorrow = 0;
    if (!readIntRange("请输入最大借阅数（1-20）：", "错误：最大借阅数应为 1–20 的整数，请重新输入。", 1, 20, &maxBorrow))
        return;

    r.borrowed = 0;
    r.maxBorrow = maxBorrow;
    r.overdue = false;
    if (!readerInsert(r)) {
        std::cout << "错误：容量已满，请调整 MAX_* 常量后重新编译。\n";
        return;
    }
    g_dirty = true;
    std::cout << "新增读者成功。\n";
}

// ---------------- 修改读者 ----------------
void readerModify() {
    char id[20];
    if (!promptExistingId("请输入要修改的读者学号（12 位数字）：", id)) return;
    int idx = findReaderById(id);
    if (idx < 0) { std::cout << "错误：未找到该读者，请重新输入。\n"; return; }

    Reader& r = readers[idx];
    std::cout << "当前信息：姓名=" << r.name << "，班级=" << r.clazz
              << "，已借数量=" << r.borrowed << "，最大借阅数=" << r.maxBorrow << "\n";

    char name[20], clazz[30];
    if (!readText("请输入新姓名：", "姓名", 19, name)) return;
    if (!readText("请输入新班级：", "班级", 29, clazz)) return;

    int maxBorrow = 0;
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        if (!readIntRange("请输入新最大借阅数（1-20）：", "错误：最大借阅数应为 1–20 的整数，请重新输入。", 1, 20, &maxBorrow))
            return;
        if (maxBorrow >= r.borrowed) break;
        std::cout << "错误：最大借阅数不得小于当前已借数量（" << r.borrowed << "），请重新输入。\n";
        if (tries == MAX_RETRY - 1) { std::cout << "已取消，返回读者管理菜单。\n"; return; }
    }

    strcpy(r.name, name);
    strcpy(r.clazz, clazz);
    r.maxBorrow = maxBorrow;
    g_dirty = true;
    std::cout << "修改读者成功。\n";
}

// ---------------- 删除读者 ----------------
void readerDelete() {
    char id[20];
    if (!promptExistingId("请输入要删除的读者学号（12 位数字）：", id)) return;
    int idx = findReaderById(id);
    if (idx < 0) { std::cout << "错误：未找到该读者，请重新输入。\n"; return; }

    // 任务书要求：存在在借或超期未还记录时不得删除
    for (int i = 0; i < borrowCount; ++i) {
        if (strcmp(borrows[i].readerId, id) == 0 && borrows[i].returnDate.year == 0) {
            std::cout << "错误：该读者有未归还图书，不得删除。\n";
            return;
        }
    }

    std::cout << "确认删除读者 " << readers[idx].name << "（" << id << "）？(y/n)：" << std::flush;
    char ans[16];
    if (!readLine(ans, sizeof(ans)) || (ans[0] != 'y' && ans[0] != 'Y')) {
        std::cout << "已取消，返回读者管理菜单。\n";
        return;
    }
    readerErase(idx);
    g_dirty = true;
    std::cout << "删除读者成功（其历史已还记录保留，用于统计）。\n";
}

// ---------------- 查找读者 ----------------
void readerFind() {
    std::cout << "\n------ 查找读者 ------\n";
    std::cout << "1. 按学号精确查找\n";
    std::cout << "2. 按姓名模糊查找\n";
    std::cout << "0. 返回\n";
    int c = readMenuChoice("请选择操作（1-2，0 返回）：", 2);
    if (c <= 0) return;

    if (c == 1) {
        char id[20];
        if (!readStudentId("请输入学号（12 位数字）：", id)) return;
        int idx = findReaderById(id);
        if (idx < 0) {
            std::cout << "查找读者结果为（共 0 条）：未找到该学号对应的读者。\n";
            return;
        }
        std::cout << "查找读者结果为（共 1 条）：\n";
        printReaderHeader();
        printReaderRow(readers[idx]);
        return;
    }

    char kw[64];
    if (!readText("请输入姓名关键词：", "姓名关键词", 19, kw)) return;
    static int hit[MAX_READER];
    int cnt = 0;
    for (int i = 0; i < readerCount; ++i)
        if (strstr(readers[i].name, kw) != NULL) hit[cnt++] = i;

    std::cout << "查找读者结果为（共 " << cnt << " 条）：";
    if (cnt == 0) std::cout << "未找到匹配的读者。\n";
    else {
        std::cout << "\n";
        printReaderHeader();
        for (int i = 0; i < cnt; ++i) printReaderRow(readers[hit[i]]);
    }
}

// ---------------- 读者列表 ----------------
void readerList() {
    if (readerCount == 0) { std::cout << "当前没有读者记录。\n"; return; }
    std::cout << "读者列表（共 " << readerCount << " 名）：\n";
    printReaderHeader();
    for (int i = 0; i < readerCount; ++i) printReaderRow(readers[i]);
}

// ---------------- 额度与超期 ----------------
bool readerCanBorrow(int idx) {
    if (idx < 0 || idx >= readerCount) return false;
    return readers[idx].borrowed < readers[idx].maxBorrow;
}

// 是否存在超期未还：未归还且（状态为超期或当天已过应还日期）
bool readerHasOverdue(int idx) {
    if (idx < 0 || idx >= readerCount) return false;
    Date now = today();
    for (int i = 0; i < borrowCount; ++i) {
        if (strcmp(borrows[i].readerId, readers[idx].id) != 0) continue;
        if (borrows[i].returnDate.year != 0) continue;
        if (borrows[i].status == STATUS_OVERDUE || overdueDays(borrows[i].dueDate, now) > 0) return true;
    }
    return false;
}
