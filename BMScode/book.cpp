// book.cpp —— 图书管理：新增、修改、删除、查找、列表排序、库存管理
// 对应设计报告 2.1 图书管理模块（book.cpp）、3.4（一）（三）折半查找与排序
#include "book.h"

// ---------------- 内部辅助：表格输出 ----------------
static void printBookHeader() {
    std::printf("%-15s %-24s %-12s %-10s %6s %6s %6s\n",
                "ISBN", "书名", "作者", "分类", "总库存", "可借", "借阅次数");
}

static void printBookRow(const Book& b) {
    std::printf("%-15s %-24s %-12s %-10s %6d %6d %6d\n",
                b.isbn, b.title, b.author, b.category, b.totalStock, b.availStock, b.borrowTimes);
}

// 提示并读取一个已存在的 ISBN：格式（13 位）与存在性不通过均重输，最多 3 次
static bool promptExistingIsbn(const char* prompt, char* out) {
    char buf[64], norm[32];
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        if (!got) { std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n"; continue; }
        normalizeIsbn(buf, norm);
        if (!validIsbn(norm)) { std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n"; continue; }
        if (findBookByIsbn(norm) < 0) { std::cout << "错误：未找到该图书，请重新输入。\n"; continue; }
        strcpy(out, norm);
        return true;
    }
    std::cout << "已取消，返回图书管理菜单。\n";
    return false;
}

// 提示并读取一个新 ISBN：格式与重复校验不通过均重输，最多 3 次
static bool promptNewIsbn(const char* prompt, char* out) {
    char buf[64], norm[32];
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        if (!got) { std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n"; continue; }
        normalizeIsbn(buf, norm);
        if (!validIsbn(norm)) { std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n"; continue; }
        if (findBookByIsbn(norm) >= 0) { std::cout << "错误：该 ISBN 已存在，请重新输入。\n"; continue; }
        strcpy(out, norm);
        return true;
    }
    std::cout << "已取消，返回图书管理菜单。\n";
    return false;
}

// ---------------- 子菜单 ----------------
void bookMenu() {
    while (true) {
        std::cout << "\n========== 图书管理 ==========\n";
        std::cout << "1. 新增图书\n";
        std::cout << "2. 修改图书\n";
        std::cout << "3. 删除图书\n";
        std::cout << "4. 查找图书\n";
        std::cout << "5. 图书列表（排序）\n";
        std::cout << "6. 库存管理\n";
        std::cout << "0. 返回上级\n";
        int c = readMenuChoice("请选择操作（1-6，0 返回上级）：", 6);
        if (c < 0) continue;
        if (c == 0) { std::cout << "已返回上级菜单。\n"; return; }
        switch (c) {
            case 1: bookAdd(); break;
            case 2: bookModify(); break;
            case 3: bookDelete(); break;
            case 4: bookFind(); break;
            case 5: bookList(); break;
            case 6: {
                std::cout << "\n------ 库存管理 ------\n";
                std::cout << "1. 库存借出（可借库存 -1）\n";
                std::cout << "2. 库存归还（可借库存 +1）\n";
                std::cout << "3. 借阅次数 +1\n";
                std::cout << "0. 返回上级\n";
                int s = readMenuChoice("请选择操作（1-3，0 返回上级）：", 3);
                if (s < 0) continue;
                if (s == 0) break;
                if (s == 1) bookBorrowOut();
                else if (s == 2) bookReturnIn();
                else if (s == 3) bookIncTimes();
                break;
            }
        }
        pauseScreen();
        if (g_eof) return;
    }
}

// ---------------- 新增图书 ----------------
void bookAdd() {
    if (bookCount >= MAX_BOOK) {
        std::cout << "错误：容量已满，请调整 MAX_* 常量后重新编译。\n";
        return;
    }
    char isbn[20];
    if (!promptNewIsbn("请输入 ISBN（13 位数字，可含连字符）：", isbn)) return;

    Book b;
    std::memset(&b, 0, sizeof(b));
    strcpy(b.isbn, isbn);
    if (!readText("请输入书名：", "书名", 59, b.title)) return;
    if (!readText("请输入作者：", "作者", 29, b.author)) return;
    if (!readText("请输入分类：", "分类", 19, b.category)) return;

    int total = 0;
    if (!readIntRange("请输入总库存（1-9999）：", "错误：总库存应为 1–9999 的整数，请重新输入。", 1, 9999, &total))
        return;

    b.totalStock = total;
    b.availStock = total;
    b.borrowTimes = 0;
    if (!bookInsert(b)) {
        std::cout << "错误：容量已满，请调整 MAX_* 常量后重新编译。\n";
        return;
    }
    g_dirty = true;
    std::cout << "新增图书成功。\n";
}

// ---------------- 修改图书 ----------------
void bookModify() {
    char isbn[20];
    if (!promptExistingIsbn("请输入要修改的图书 ISBN（13 位数字）：", isbn)) return;
    int idx = findBookByIsbn(isbn);
    if (idx < 0) { std::cout << "错误：未找到该图书，请重新输入。\n"; return; }

    Book& b = books[idx];
    std::cout << "当前信息：书名=" << b.title << "，作者=" << b.author << "，分类=" << b.category
              << "，总库存=" << b.totalStock << "，可借库存=" << b.availStock << "，借阅次数=" << b.borrowTimes << "\n";

    char title[60], author[30], category[20];
    if (!readText("请输入新书名：", "书名", 59, title)) return;
    if (!readText("请输入新作者：", "作者", 29, author)) return;
    if (!readText("请输入新分类：", "分类", 19, category)) return;

    int borrowed = b.totalStock - b.availStock;      // 已借出数量，修改总库存时不得小于它
    int newTotal = 0;
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        if (!readIntRange("请输入新总库存（1-9999）：", "错误：总库存应为 1–9999 的整数，请重新输入。", 1, 9999, &newTotal))
            return;
        if (newTotal >= borrowed) break;
        std::cout << "错误：总库存不得小于已借出数量（" << borrowed << "），请重新输入。\n";
        if (tries == MAX_RETRY - 1) { std::cout << "已取消，返回图书管理菜单。\n"; return; }
    }

    strcpy(b.title, title);
    strcpy(b.author, author);
    strcpy(b.category, category);
    b.availStock = newTotal - borrowed;              // 可借库存按「新总库存 - 已借出」同步调整
    b.totalStock = newTotal;
    g_dirty = true;
    std::cout << "修改图书成功。\n";
}

// ---------------- 删除图书 ----------------
void bookDelete() {
    char isbn[20];
    if (!promptExistingIsbn("请输入要删除的图书 ISBN（13 位数字）：", isbn)) return;
    int idx = findBookByIsbn(isbn);
    if (idx < 0) { std::cout << "错误：未找到该图书，请重新输入。\n"; return; }

    // 存在未归还的借阅记录时拒绝删除，避免悬空引用
    for (int i = 0; i < borrowCount; ++i) {
        if (strcmp(borrows[i].isbn, isbn) == 0 && borrows[i].returnDate.year == 0) {
            std::cout << "错误：该图书存在未归还的借阅记录，不得删除。\n";
            return;
        }
    }
    if (books[idx].availStock != books[idx].totalStock) {
        std::cout << "错误：该图书尚有借出未归还的库存，不得删除。\n";
        return;
    }

    std::cout << "确认删除《" << books[idx].title << "》？(y/n)：" << std::flush;
    char ans[16];
    if (!readLine(ans, sizeof(ans)) || (ans[0] != 'y' && ans[0] != 'Y')) {
        std::cout << "已取消，返回图书管理菜单。\n";
        return;
    }
    bookErase(idx);
    g_dirty = true;
    std::cout << "删除图书成功。\n";
}

// ---------------- 查找图书 ----------------
void bookFind() {
    std::cout << "\n------ 查找图书 ------\n";
    std::cout << "1. 按 ISBN 精确查找\n";
    std::cout << "2. 按书名模糊查找\n";
    std::cout << "3. 按作者模糊查找\n";
    std::cout << "0. 返回\n";
    int c = readMenuChoice("请选择操作（1-3，0 返回）：", 3);
    if (c <= 0) return;

    if (c == 1) {
        char isbn[20];
        if (!readIsbn("请输入 ISBN（13 位数字）：", isbn)) return;
        int idx = findBookByIsbn(isbn);
        if (idx < 0) {
            std::cout << "查找图书结果为（共 0 条）：未找到该 ISBN 对应的图书。\n";
            return;
        }
        std::cout << "查找图书结果为（共 1 条）：\n";
        printBookHeader();
        printBookRow(books[idx]);
        return;
    }

    char kw[64];
    const char* prompt = (c == 2) ? "请输入书名关键词：" : "请输入作者关键词：";
    const char* field  = (c == 2) ? "书名关键词" : "作者关键词";
    if (!readText(prompt, field, 29, kw)) return;

    static int hit[MAX_BOOK];
    int cnt = 0;
    for (int i = 0; i < bookCount; ++i) {
        const char* src = (c == 2) ? books[i].title : books[i].author;
        if (strstr(src, kw) != NULL) hit[cnt++] = i;   // strstr 顺序扫描做模糊匹配
    }
    std::cout << "查找图书结果为（共 " << cnt << " 条）：";
    if (cnt == 0) std::cout << "未找到匹配的图书。\n";
    else {
        std::cout << "\n";
        printBookHeader();
        for (int i = 0; i < cnt; ++i) printBookRow(books[hit[i]]);
    }
}

// ---------------- 排序（下标索引数组 + 选择排序） ----------------
static bool bookBefore(const Book& a, const Book& b, int key, bool desc) {
    int c = 0;
    if (key == 0) c = strcmp(a.title, b.title);
    else if (key == 1) c = strcmp(a.author, b.author);
    else if (key == 2) c = (a.availStock > b.availStock) - (a.availStock < b.availStock);
    else c = (a.borrowTimes > b.borrowTimes) - (a.borrowTimes < b.borrowTimes);
    if (desc) c = -c;
    if (c != 0) return c < 0;
    return strcmp(a.isbn, b.isbn) < 0;      // 键值相同按 ISBN 升序，结果稳定
}

void sortIndex(int* idx, int n, int key, bool desc) {
    for (int i = 0; i < n - 1; ++i) {
        int best = i;
        for (int j = i + 1; j < n; ++j)
            if (bookBefore(books[idx[j]], books[idx[best]], key, desc)) best = j;
        if (best != i) { int t = idx[i]; idx[i] = idx[best]; idx[best] = t; }
    }
}

// ---------------- 图书列表（排序显示） ----------------
void bookList() {
    if (bookCount == 0) { std::cout << "当前没有图书记录。\n"; return; }

    std::cout << "\n请选择排序字段：\n";
    std::cout << "1. 书名\n2. 作者\n3. 可借库存\n4. 借阅次数\n";
    int key = readMenuChoice("请选择操作（1-4）：", 4);
    if (key <= 0) return;

    std::cout << "请选择排序方式：\n1. 升序\n2. 降序\n";
    int ord = readMenuChoice("请选择操作（1-2）：", 2);
    if (ord <= 0) return;

    static int idx[MAX_BOOK];
    for (int i = 0; i < bookCount; ++i) idx[i] = i;
    sortIndex(idx, bookCount, key - 1, ord == 2);

    const char* keyName[] = {"书名", "作者", "可借库存", "借阅次数"};
    std::cout << "图书列表（共 " << bookCount << " 条，按" << keyName[key - 1]
              << (ord == 2 ? "降序" : "升序") << "）：\n";
    printBookHeader();
    for (int i = 0; i < bookCount; ++i) printBookRow(books[idx[i]]);
}

// ---------------- 库存管理 ----------------
void bookBorrowOut() {
    char isbn[20];
    if (!promptExistingIsbn("请输入图书 ISBN（13 位数字）：", isbn)) return;
    int idx = findBookByIsbn(isbn);
    if (books[idx].availStock <= 0) {
        std::cout << "错误：可借库存为 0，无法借出。\n";
        return;
    }
    books[idx].availStock--;
    g_dirty = true;
    std::cout << "库存借出成功，可借库存 = " << books[idx].availStock << "。\n";
}

void bookReturnIn() {
    char isbn[20];
    if (!promptExistingIsbn("请输入图书 ISBN（13 位数字）：", isbn)) return;
    int idx = findBookByIsbn(isbn);
    if (books[idx].availStock >= books[idx].totalStock) {
        std::cout << "错误：可借库存已等于总库存，无法归还。\n";
        return;
    }
    books[idx].availStock++;
    g_dirty = true;
    std::cout << "库存归还成功，可借库存 = " << books[idx].availStock << "。\n";
}

void bookIncTimes() {
    char isbn[20];
    if (!promptExistingIsbn("请输入图书 ISBN（13 位数字）：", isbn)) return;
    int idx = findBookByIsbn(isbn);
    books[idx].borrowTimes++;
    g_dirty = true;
    std::cout << "借阅次数 +1 成功，当前借阅次数 = " << books[idx].borrowTimes << "。\n";
}
