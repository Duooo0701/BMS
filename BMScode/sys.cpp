// sys.cpp —— 系统与文件：启动加载、全量保存、数据初始化、数据重建、文件检查、口令修改
// 对应设计报告 2.5 系统与文件模块（sys.cpp）、3.2 数据文件存储格式、3.3 数据一致性约束
#include "sys.h"
#include "borrow.h"

char g_adminPwd[32] = "123456";

// 各文件加载时跳过的坏行数，供 loadAll 汇总提示
static int g_badBookLines = 0;
static int g_badReaderLines = 0;
static int g_badBorrowLines = 0;

// =====================================================================
// 一、口令文件（admin.cfg）
// =====================================================================
static void loadAdminPwd() {
    std::ifstream fin("admin.cfg");
    if (!fin) return;                               // 无口令文件时使用默认口令
    char line[64];
    if (fin.getline(line, sizeof(line))) {
        trim(line);
        if (line[0] != '\0') safeCopy(g_adminPwd, sizeof(g_adminPwd), line);
    }
}

static void saveAdminPwd() {
    std::ofstream fout("admin.cfg", std::ios::out | std::ios::trunc);
    if (fout) fout << g_adminPwd << '\n';
}

// =====================================================================
// 二、加载
// =====================================================================

// 读取 books.txt：每行 ISBN|书名|作者|分类|总库存|可借库存|借阅次数
bool loadBooks() {
    bookCount = 0;
    g_badBookLines = 0;
    std::ifstream fin("books.txt");
    if (!fin) { std::cout << "books.txt 不存在，按空库启动。\n"; return true; }

    char line[512];
    while (fin.getline(line, sizeof(line)) && bookCount < MAX_BOOK) {
        if (line[0] == '\0') continue;
        Book b;
        std::memset(&b, 0, sizeof(b));
        int n = std::sscanf(line, "%19[^|]|%59[^|]|%29[^|]|%19[^|]|%d|%d|%d",
                            b.isbn, b.title, b.author, b.category,
                            &b.totalStock, &b.availStock, &b.borrowTimes);
        if (n != 7) { ++g_badBookLines; continue; }
        if (!validIsbn(b.isbn) || b.totalStock < 0 || b.availStock < 0 ||
            b.availStock > b.totalStock || b.borrowTimes < 0) { ++g_badBookLines; continue; }
        if (findBookByIsbn(b.isbn) >= 0) { ++g_badBookLines; continue; }   // 重复主键按坏行跳过
        bookInsert(b);                                                     // 有序插入，保证折半查找可用
    }
    return true;
}

// 读取 readers.txt：每行 学号|姓名|班级|已借数量|最大借阅数|是否超期(0/1)
bool loadReaders() {
    readerCount = 0;
    g_badReaderLines = 0;
    std::ifstream fin("readers.txt");
    if (!fin) { std::cout << "readers.txt 不存在，按空库启动。\n"; return true; }

    char line[512];
    while (fin.getline(line, sizeof(line)) && readerCount < MAX_READER) {
        if (line[0] == '\0') continue;
        Reader r;
        std::memset(&r, 0, sizeof(r));
        int od = 0;
        int n = std::sscanf(line, "%19[^|]|%19[^|]|%29[^|]|%d|%d|%d",
                            r.id, r.name, r.clazz, &r.borrowed, &r.maxBorrow, &od);
        if (n != 6) { ++g_badReaderLines; continue; }
        if (!validStudentId(r.id) || r.borrowed < 0 || r.maxBorrow < 1 || r.borrowed > r.maxBorrow) {
            ++g_badReaderLines;
            continue;
        }
        if (findReaderById(r.id) >= 0) { ++g_badReaderLines; continue; }
        r.overdue = (od != 0);
        readerInsert(r);
    }
    return true;
}

// 读取 borrows.txt：每行 记录号|学号|ISBN|借出|应还|归还|状态|罚款|续借次数
bool loadBorrows() {
    borrowCount = 0;
    g_badBorrowLines = 0;
    std::ifstream fin("borrows.txt");
    if (!fin) { std::cout << "borrows.txt 不存在，按空库启动。\n"; return true; }

    char line[512];
    while (fin.getline(line, sizeof(line)) && borrowCount < MAX_BORROW) {
        if (line[0] == '\0') continue;
        int id = 0, st = 0, renew = 0;
        char rid[20], isbn[20];
        Date bd, dd, rd;
        double fine = 0.0;
        int n = std::sscanf(line, "%d|%19[^|]|%19[^|]|%d-%d-%d|%d-%d-%d|%d-%d-%d|%d|%lf|%d",
                            &id, rid, isbn,
                            &bd.year, &bd.month, &bd.day,
                            &dd.year, &dd.month, &dd.day,
                            &rd.year, &rd.month, &rd.day,
                            &st, &fine, &renew);
        if (n != 15) { ++g_badBorrowLines; continue; }   // 3 个整数 + 2 个字符串 + 3 组日期共 15 项
        if (id <= 0 || !validStudentId(rid) || !validIsbn(isbn)) { ++g_badBorrowLines; continue; }
        if (!validDate(bd) || !validDate(dd) || !validDate(rd)) { ++g_badBorrowLines; continue; }
        if (st != STATUS_BORROWING && st != STATUS_RETURNED && st != STATUS_OVERDUE) { ++g_badBorrowLines; continue; }
        if (fine < 0 || renew < 0) { ++g_badBorrowLines; continue; }

        bool dup = false;
        for (int i = 0; i < borrowCount; ++i)
            if (borrows[i].recordId == id) { dup = true; break; }
        if (dup) { ++g_badBorrowLines; continue; }

        Borrow& b = borrows[borrowCount++];
        std::memset(&b, 0, sizeof(b));
        b.recordId = id;
        strcpy(b.readerId, rid);
        strcpy(b.isbn, isbn);
        b.borrowDate = bd;
        b.dueDate = dd;
        b.returnDate = rd;
        b.status = st;
        b.fine = fine;
        b.renewCount = renew;
    }

    // 按记录号升序整理（插入排序），保证按记录号折半查找可用
    for (int i = 1; i < borrowCount; ++i) {
        Borrow key = borrows[i];
        int j = i - 1;
        while (j >= 0 && borrows[j].recordId > key.recordId) { borrows[j + 1] = borrows[j]; --j; }
        borrows[j + 1] = key;
    }
    return true;
}

// 启动加载：三文件依次读入 → 刷新超期状态 → 由最大记录号重建记录号发生器
bool loadAll() {
    bookCount = readerCount = borrowCount = 0;
    loadBooks();
    loadReaders();
    loadBorrows();
    refreshOverdue();

    int maxId = 0;
    for (int i = 0; i < borrowCount; ++i)
        if (borrows[i].recordId > maxId) maxId = borrows[i].recordId;
    g_nextRecordId = maxId + 1;
    g_dirty = false;
    loadAdminPwd();

    int bad = g_badBookLines + g_badReaderLines + g_badBorrowLines;
    std::cout << "数据加载完成：图书 " << bookCount << " 本，读者 " << readerCount
              << " 名，借阅记录 " << borrowCount << " 条";
    if (bad > 0) std::cout << "，跳过坏行 " << bad << " 行（books " << g_badBookLines
                           << " / readers " << g_badReaderLines << " / borrows " << g_badBorrowLines << "）";
    std::cout << "。\n";
    return true;
}

// =====================================================================
// 三、保存
// =====================================================================
bool saveBooks() {
    std::ofstream fout("books.txt", std::ios::out | std::ios::trunc);
    if (!fout) { std::cout << "错误：无法写入 books.txt，请检查文件是否被占用。\n"; return false; }
    for (int i = 0; i < bookCount; ++i) {
        const Book& b = books[i];
        fout << b.isbn << '|' << b.title << '|' << b.author << '|' << b.category << '|'
             << b.totalStock << '|' << b.availStock << '|' << b.borrowTimes << '\n';
    }
    return fout.good();
}

bool saveReaders() {
    std::ofstream fout("readers.txt", std::ios::out | std::ios::trunc);
    if (!fout) { std::cout << "错误：无法写入 readers.txt，请检查文件是否被占用。\n"; return false; }
    for (int i = 0; i < readerCount; ++i) {
        const Reader& r = readers[i];
        fout << r.id << '|' << r.name << '|' << r.clazz << '|'
             << r.borrowed << '|' << r.maxBorrow << '|' << (r.overdue ? 1 : 0) << '\n';
    }
    return fout.good();
}

bool saveBorrows() {
    std::ofstream fout("borrows.txt", std::ios::out | std::ios::trunc);
    if (!fout) { std::cout << "错误：无法写入 borrows.txt，请检查文件是否被占用。\n"; return false; }
    for (int i = 0; i < borrowCount; ++i) {
        const Borrow& b = borrows[i];
        char d1[16], d2[16], d3[16];
        formatDate(b.borrowDate, d1);
        formatDate(b.dueDate, d2);
        formatDate(b.returnDate, d3);
        fout << b.recordId << '|' << b.readerId << '|' << b.isbn << '|'
             << d1 << '|' << d2 << '|' << d3 << '|'
             << b.status << '|' << std::fixed << std::setprecision(2) << b.fine << '|'
             << b.renewCount << '\n';
    }
    return fout.good();
}

// 全量覆写三个文件；全部成功才清除脏标记
bool saveAll() {
    bool a = saveBooks();
    bool b = saveReaders();
    bool c = saveBorrows();
    if (a && b && c) {
        g_dirty = false;
        std::cout << "数据保存成功（books.txt / readers.txt / borrows.txt 已更新）。\n";
        return true;
    }
    std::cout << "错误：数据保存失败，请检查文件是否被占用后重试。\n";
    return false;
}

// =====================================================================
// 四、数据初始化与数据重建
// =====================================================================
void initData() {
    std::cout << "警告：此操作将清空全部图书、读者与借阅记录，且不可恢复。\n";
    std::cout << "确认清空全部数据？(y/n)：" << std::flush;
    char ans[16];
    if (!readLine(ans, sizeof(ans)) || (ans[0] != 'y' && ans[0] != 'Y')) {
        std::cout << "已取消，返回系统管理菜单。\n";
        return;
    }
    bookCount = readerCount = borrowCount = 0;
    g_nextRecordId = 1;
    g_dirty = false;
    saveBooks();
    saveReaders();
    saveBorrows();
    std::cout << "数据初始化完成：三类数组已清空，记录号已重置为 1，三个数据文件已覆写为空。\n";
}

// 由借阅记录反推校正派生字段（表 3-2 不变式）
void rebuildData() {
    refreshOverdue();

    for (int i = 0; i < bookCount; ++i) {
        int times = 0, out = 0;
        for (int j = 0; j < borrowCount; ++j) {
            if (strcmp(borrows[j].isbn, books[i].isbn) != 0) continue;
            ++times;                                        // 借阅次数 = 该 ISBN 的记录总条数
            if (borrows[j].returnDate.year == 0) ++out;     // 未归还条数
        }
        books[i].borrowTimes = times;
        books[i].availStock = books[i].totalStock - out;
        if (books[i].availStock < 0) books[i].availStock = 0;
        if (books[i].availStock > books[i].totalStock) books[i].availStock = books[i].totalStock;
    }

    for (int i = 0; i < readerCount; ++i) {
        int out = 0;
        for (int j = 0; j < borrowCount; ++j)
            if (borrows[j].returnDate.year == 0 && strcmp(borrows[j].readerId, readers[i].id) == 0) ++out;
        readers[i].borrowed = out;                          // 已借数量 = 未归还记录条数
    }

    refreshOverdue();                                        // 超期状态与超期标记
    g_dirty = true;
    std::cout << "数据重建完成：已按借阅记录反推校正可借库存、借阅次数、已借数量与超期标记。\n";
}

// =====================================================================
// 五、加载/保存检查
// =====================================================================
static int countFileLines(const char* fileName, bool& exists) {
    std::ifstream fin(fileName);
    exists = fin.is_open();
    if (!exists) return -1;
    int n = 0;
    char line[1024];
    while (fin.getline(line, sizeof(line))) if (line[0] != '\0') ++n;
    return n;
}

static void checkOneFile(const char* name, int memCount) {
    bool exists = false;
    int lines = countFileLines(name, exists);
    if (!exists) {
        std::cout << "  [" << name << "] 文件不存在（下次保存时将自动生成），内存计数 = " << memCount << "\n";
        return;
    }
    std::cout << "  [" << name << "] 存在，文件行数 = " << lines << "，内存计数 = " << memCount
              << "，" << (lines == memCount ? "一致" : "不一致（提示：执行数据重建或重新保存）") << "\n";
}

void checkFiles() {
    std::cout << "\n========== 加载 / 保存检查 ==========\n";
    int problems = 0;

    std::cout << "一、文件存在性与行数对比\n";
    checkOneFile("books.txt", bookCount);
    checkOneFile("readers.txt", readerCount);
    checkOneFile("borrows.txt", borrowCount);

    std::cout << "二、主键重复检查（数组已按主键升序，只需比较相邻元素）\n";
    int dupBook = 0, dupReader = 0, dupBorrow = 0;
    for (int i = 1; i < bookCount; ++i) if (strcmp(books[i - 1].isbn, books[i].isbn) == 0) ++dupBook;
    for (int i = 1; i < readerCount; ++i) if (strcmp(readers[i - 1].id, readers[i].id) == 0) ++dupReader;
    for (int i = 1; i < borrowCount; ++i) if (borrows[i - 1].recordId == borrows[i].recordId) ++dupBorrow;
    std::cout << "  图书 ISBN 重复 " << dupBook << " 组，读者学号重复 " << dupReader
              << " 组，记录号重复 " << dupBorrow << " 组\n";
    problems += dupBook + dupReader + dupBorrow;

    std::cout << "三、库存与计数越界检查\n";
    int badStock = 0, badBorrowed = 0;
    for (int i = 0; i < bookCount; ++i) {
        if (books[i].availStock < 0 || books[i].availStock > books[i].totalStock || books[i].borrowTimes < 0) {
            std::cout << "  异常图书：" << books[i].isbn << "（总库存 " << books[i].totalStock
                      << "，可借 " << books[i].availStock << "，借阅次数 " << books[i].borrowTimes << "）\n";
            ++badStock;
        }
    }
    for (int i = 0; i < readerCount; ++i) {
        if (readers[i].borrowed < 0 || readers[i].borrowed > readers[i].maxBorrow) {
            std::cout << "  异常读者：" << readers[i].id << "（已借 " << readers[i].borrowed
                      << "，最大借阅数 " << readers[i].maxBorrow << "）\n";
            ++badBorrowed;
        }
    }
    std::cout << "  库存越界图书 " << badStock << " 本，已借数量异常读者 " << badBorrowed << " 名\n";
    problems += badStock + badBorrowed;

    std::cout << "四、一致性抽查（已借数量、可借库存与借阅记录对照）\n";
    int mismatch = 0;
    for (int i = 0; i < readerCount; ++i) {
        int out = 0;
        for (int j = 0; j < borrowCount; ++j)
            if (borrows[j].returnDate.year == 0 && strcmp(borrows[j].readerId, readers[i].id) == 0) ++out;
        if (out != readers[i].borrowed) {
            std::cout << "  读者 " << readers[i].id << "：已借数量 = " << readers[i].borrowed
                      << "，未归还记录 = " << out << "（建议执行数据重建）\n";
            ++mismatch;
        }
    }
    for (int i = 0; i < bookCount; ++i) {
        int out = 0;
        for (int j = 0; j < borrowCount; ++j)
            if (borrows[j].returnDate.year == 0 && strcmp(borrows[j].isbn, books[i].isbn) == 0) ++out;
        if (books[i].totalStock - books[i].availStock != out) {
            std::cout << "  图书 " << books[i].isbn << "：借出数 = " << (books[i].totalStock - books[i].availStock)
                      << "，未归还记录 = " << out << "（建议执行数据重建）\n";
            ++mismatch;
        }
    }
    problems += mismatch;
    if (mismatch == 0) std::cout << "  派生字段与借阅记录一致。\n";

    std::cout << "检查完成：" << (problems == 0 ? "未发现异常。" : "发现异常，请按提示处理。") << "\n";
}

// =====================================================================
// 六、口令修改与系统管理员菜单
// =====================================================================
void changePassword() {
    std::cout << "请输入原口令：" << std::flush;
    char buf[64];
    if (!readLine(buf, sizeof(buf))) {
        std::cout << "已取消，返回系统管理菜单。\n";
        return;
    }
    if (strcmp(buf, g_adminPwd) != 0) {
        std::cout << "错误：原口令不正确。\n";
        return;
    }
    char np[32];
    if (!readText("请输入新口令（1-19 个字符）：", "新口令", 19, np)) return;
    safeCopy(g_adminPwd, sizeof(g_adminPwd), np);
    saveAdminPwd();
    std::cout << "口令修改成功，即时生效。\n";
}

void sysMenu() {
    while (true) {
        std::cout << "\n========== 系统管理员主菜单 ==========\n";
        std::cout << "1. 数据初始化\n";
        std::cout << "2. 数据重建\n";
        std::cout << "3. 手动保存\n";
        std::cout << "4. 加载/保存检查\n";
        std::cout << "5. 密码修改\n";
        std::cout << "0. 返回登录\n";
        int c = readMenuChoice("请选择操作（1-5，0 返回登录）：", 5);
        if (c < 0) continue;
        if (c == 0) { std::cout << "已返回登录界面。\n"; return; }
        switch (c) {
            case 1: initData(); break;
            case 2: rebuildData(); break;
            case 3: saveAll(); break;
            case 4: checkFiles(); break;
            case 5: changePassword(); break;
        }
        pauseScreen();
        if (g_eof) return;
    }
}
