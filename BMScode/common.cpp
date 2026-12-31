// common.cpp —— 全局数组定义、输入校验、字符串与日期工具、折半查找与数组插删
// 对应设计报告 2.7 操作提示规范、2.8 输入校验与重输机制、3.4 核心算法设计
#include "common.h"

#ifdef _WIN32
#include <windows.h>
static UINT g_consoleInputCP = 0;      // 控制台输入代码页，initConsole() 中记录
#endif

// ---------------- 控制台中文编码自适应 ----------------
// 源码字符串与数据文件统一 UTF-8；中文 Windows 控制台默认代码页为 GBK(936)。
// 输出侧把控制台输出代码页设为 UTF-8，使 printf / cout 的中文字面量正常显示；
// 输入侧保持原有代码页不变，仅在 GBK 输入时把该行转成 UTF-8，保证中文关键词
// 的模糊查找、比较与文件读写都使用同一种编码。
// 判断一行字节是否已是合法 UTF-8（纯 ASCII 也算）：GBK 中文一般不满足 UTF-8 续字节规则
static bool isUtf8Bytes(const unsigned char* s) {
    while (*s != 0) {
        unsigned c = *s++;
        if (c < 0x80) continue;
        int need;
        if (c >= 0xC2 && c <= 0xDF) need = 1;
        else if (c >= 0xE0 && c <= 0xEF) need = 2;
        else if (c >= 0xF0 && c <= 0xF4) need = 3;
        else return false;
        for (int i = 0; i < need; ++i) {
            if (*s == 0 || (*s & 0xC0) != 0x80) return false;
            ++s;
        }
    }
    return true;
}

static void convertConsoleInput(char* buf, int size) {
#ifdef _WIN32
    if (g_consoleInputCP != 936 && g_consoleInputCP != 54936) return;   // 非 GBK 输入不转换
    if (isUtf8Bytes((const unsigned char*)buf)) return;                  // 已是 UTF-8 / 纯 ASCII，不转换
    int wlen = MultiByteToWideChar(g_consoleInputCP, 0, buf, -1, NULL, 0);
    if (wlen <= 0) return;
    wchar_t* w = new wchar_t[wlen];
    if (MultiByteToWideChar(g_consoleInputCP, 0, buf, -1, w, wlen) <= 0) { delete[] w; return; }
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n > 0 && n <= size) WideCharToMultiByte(CP_UTF8, 0, w, -1, buf, n, NULL, NULL);
    delete[] w;
#endif
}

static bool g_literalUtf8 = true;        // 程序内中文字面量是否为 UTF-8（由探测串判断）

void initConsole() {
#ifdef _WIN32
    // 探测编译后的中文字面量编码：默认 UTF-8；若编译时加了 -fexec-charset=gbk 则为 GBK。
    // 这样两种 Dev-C++ 设置都能自动显示正常中文，不需要使用者改代码。
    static const char probe[] = "中文";
    g_literalUtf8 = ((unsigned char)probe[0] == 0xE4 && (unsigned char)probe[1] == 0xB8);

    g_consoleInputCP = GetConsoleCP();   // 输入代码页保持系统原值（通常为 936）
    if (g_literalUtf8) {
        SetConsoleOutputCP(CP_UTF8);     // 字面量 UTF-8 → 控制台按 UTF-8 解释
    } else {
        SetConsoleOutputCP(936);         // 字面量 GBK → 控制台按 GBK 解释
        SetConsoleCP(936);
        g_consoleInputCP = 0;           // GBK 输入与字面量一致，无需转换
    }
#endif
}

// ---------------- 全局数据定义 ----------------
Book   books[MAX_BOOK];
int    bookCount = 0;
Reader readers[MAX_READER];
int    readerCount = 0;
Borrow borrows[MAX_BORROW];
int    borrowCount = 0;
bool   g_dirty = false;
int    g_nextRecordId = 1;
bool   g_eof = false;

// =====================================================================
// 一、输入与提示
// =====================================================================

// 读取一行输入：去掉首尾空白（含 \r），空行或读失败返回 false 且不打印提示，
// 由调用方决定提示措辞（菜单场景提示「无效选项」，字段场景提示字段规则）。
bool readLine(char* out, int size) {
    char buf[1024];
    out[0] = '\0';
    if (!std::cin.getline(buf, sizeof(buf))) {
        if (std::cin.eof()) { g_eof = true; return false; }
        std::cin.clear();                       // 行超长导致 failbit，清状态后丢弃余下字符
        std::cin.ignore(10000, '\n');
        return false;
    }
    trim(buf);
    convertConsoleInput(buf, sizeof(buf));   // GBK 控制台输入 → UTF-8（纯 ASCII 输入不受影响）
    if (buf[0] == '\0') return false;
    safeCopy(out, size, buf);
    return true;
}

// 文本字段：非空、长度不超过 maxLen 字节、不含字段分隔符「|」，最多重输 3 次
bool readText(const char* prompt, const char* fieldName, int maxLen, char* out) {
    char buf[512];
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        if (!got || strchr(buf, '|') != NULL || (int)strlen(buf) > maxLen) {
            std::printf("错误：%s不能为空、不超过 %d 个字符且不能含 |，请重新输入。\n", fieldName, maxLen);
            continue;
        }
        strcpy(out, buf);
        return true;
    }
    std::cout << "已取消，返回上级菜单。\n";
    return false;
}

// 严格整数解析（仅允许可选负号 + 数字，不接受空格与字母）
static bool parseIntStrict(const char* s, int* out) {
    if (s == NULL || s[0] == '\0') return false;
    int i = 0;
    bool neg = false;
    if (s[0] == '-') { neg = true; i = 1; if (s[i] == '\0') return false; }
    long long v = 0;
    for (; s[i] != '\0'; ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
        v = v * 10 + (s[i] - '0');
        if (v > 100000000LL) return false;
    }
    *out = (int)(neg ? -v : v);
    return true;
}

// 区间整数：不合法打印 errMsg 并重输，最多 3 次
bool readIntRange(const char* prompt, const char* errMsg, int lo, int hi, int* out) {
    char buf[64];
    int v = 0;
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        if (!got || !parseIntStrict(buf, &v) || v < lo || v > hi) {
            std::cout << errMsg << "\n";
            continue;
        }
        *out = v;
        return true;
    }
    std::cout << "已取消，返回上级菜单。\n";
    return false;
}

// 菜单选项：打印提示并读一行；非法选项打印「无效选项，请重新输入。」返回 -1；
// 输入流结束返回 0（按返回上级处理，避免死循环）
int readMenuChoice(const char* prompt, int maxOption) {
    char buf[64];
    int v = 0;
    std::cout << prompt << std::flush;
    bool got = readLine(buf, sizeof(buf));
    if (!got && g_eof) return 0;
    if (!got || !parseIntStrict(buf, &v) || v < 0 || v > maxOption) {
        std::cout << "无效选项，请重新输入。\n";
        return -1;
    }
    return v;
}

// 学号：恰好 12 位数字
bool validStudentId(const char* s) {
    if (s == NULL) return false;
    if (strlen(s) != 12) return false;
    for (int i = 0; i < 12; ++i)
        if (s[i] < '0' || s[i] > '9') return false;
    return true;
}

// ISBN 归一化：去掉连字符，其余字符原样保留
void normalizeIsbn(const char* in, char* out) {
    int j = 0;
    for (int i = 0; in[i] != '\0' && j < 19; ++i) {
        if (in[i] == '-') continue;
        out[j++] = in[i];
    }
    out[j] = '\0';
}

// ISBN：恰好 13 位数字
bool validIsbn(const char* s) {
    if (s == NULL) return false;
    if (strlen(s) != 13) return false;
    for (int i = 0; i < 13; ++i)
        if (s[i] < '0' || s[i] > '9') return false;
    return true;
}

// 带提示的学号输入（格式校验 + 重输循环）
bool readStudentId(const char* prompt, char* out) {
    char buf[64];
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        if (got && validStudentId(buf)) { strcpy(out, buf); return true; }
        std::cout << "错误：学号应为 12 位数字，请重新输入。\n";
    }
    std::cout << "已取消，返回上级菜单。\n";
    return false;
}

// 带提示的 ISBN 输入：先去连字符再校验 13 位数字
bool readIsbn(const char* prompt, char* out) {
    char buf[64], norm[32];
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        if (got) {
            normalizeIsbn(buf, norm);
            if (validIsbn(norm)) { strcpy(out, norm); return true; }
        }
        std::cout << "错误：ISBN 应为 13 位数字，请重新输入。\n";
    }
    std::cout << "已取消，返回上级菜单。\n";
    return false;
}

// 带提示的记录号输入：正整数，且记录存在、未归还
bool readRecordId(const char* prompt, int* out) {
    char buf[64];
    int v = 0;
    for (int tries = 0; tries < MAX_RETRY; ++tries) {
        std::cout << prompt << std::flush;
        bool got = readLine(buf, sizeof(buf));
        if (!got && g_eof) return false;
        bool valid = false;
        if (got && parseIntStrict(buf, &v) && v > 0) {
            int idx = findBorrowById(v);
            if (idx >= 0 && borrows[idx].status != STATUS_RETURNED && borrows[idx].returnDate.year == 0)
                valid = true;
        }
        if (valid) { *out = v; return true; }
        std::cout << "错误：未找到该记录号或记录已归还，请重新输入。\n";
    }
    std::cout << "已取消，返回上级菜单。\n";
    return false;
}

// =====================================================================
// 二、字符串工具
// =====================================================================
void trim(char* s) {
    char* p = s;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
    if (p != s) memmove(s, p, strlen(p) + 1);
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r' || s[n - 1] == '\n'))
        s[--n] = '\0';
}

void safeCopy(char* dst, int dstSize, const char* src) {
    if (dstSize <= 0) return;
    int i = 0;
    for (; i < dstSize - 1 && src[i] != '\0'; ++i) dst[i] = src[i];
    dst[i] = '\0';
}

// =====================================================================
// 三、日期工具
// =====================================================================

// 校验日期合法性；0/0/0 表示「未填写」，视为合法
bool validDate(Date d) {
    if (d.year == 0 && d.month == 0 && d.day == 0) return true;
    if (d.year < 1900 || d.year > 2200) return false;
    if (d.month < 1 || d.month > 12) return false;
    static const int md[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int dim = md[d.month] + (d.month == 2 && isLeap(d.year) ? 1 : 0);
    return d.day >= 1 && d.day <= dim;
}

Date today() {
    std::time_t t = std::time(NULL);
    std::tm* lt = std::localtime(&t);
    Date d;
    d.year = lt->tm_year + 1900;
    d.month = lt->tm_mon + 1;
    d.day = lt->tm_mday;
    return d;
}

bool isLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

// 日期换算为从公元 1 年 1 月 1 日起的累计天数序号，两日期相减即天数差
int dateToDays(Date d) {
    static const int md[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int days = 0;
    for (int y = 1; y < d.year; ++y) days += isLeap(y) ? 366 : 365;
    for (int m = 1; m < d.month; ++m)
        days += md[m] + (m == 2 && isLeap(d.year) ? 1 : 0);
    return days + d.day;
}

Date dateAdd(Date d, int n) {
    static const int md[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int y = d.year, m = d.month, day = d.day + n;
    while (true) {
        int dim = md[m] + (m == 2 && isLeap(y) ? 1 : 0);
        if (day <= dim) break;
        day -= dim;
        if (++m > 12) { m = 1; ++y; }
    }
    Date r;
    r.year = y; r.month = m; r.day = day;
    return r;
}

int overdueDays(Date due, Date today) {
    int k = dateToDays(today) - dateToDays(due);
    return k > 0 ? k : 0;
}

double calcFine(int days) { return days * FINE_PER_DAY; }

void formatDate(Date d, char* out) {
    std::sprintf(out, "%04d-%02d-%02d", d.year, d.month, d.day);
}

// =====================================================================
// 四、折半查找与结构体数组插删
// =====================================================================

// 折半查找图书（books 按 ISBN 升序）
int findBookByIsbn(const char* key) {
    int lo = 0, hi = bookCount - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int c = strcmp(books[mid].isbn, key);
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

// 折半查找读者（readers 按学号升序）
int findReaderById(const char* key) {
    int lo = 0, hi = readerCount - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        int c = strcmp(readers[mid].id, key);
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

// 折半查找借阅记录（borrows 按记录号升序追加）
int findBorrowById(int recordId) {
    int lo = 0, hi = borrowCount - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (borrows[mid].recordId == recordId) return mid;
        if (borrows[mid].recordId < recordId) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

// 有序插入位置（第一个 ISBN >= key 的下标）
int lowerBoundIsbn(const char* key) {
    int lo = 0, hi = bookCount;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (strcmp(books[mid].isbn, key) < 0) lo = mid + 1; else hi = mid;
    }
    return lo;
}

// 有序插入位置（第一个学号 >= key 的下标）
int lowerBoundId(const char* key) {
    int lo = 0, hi = readerCount;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (strcmp(readers[mid].id, key) < 0) lo = mid + 1; else hi = mid;
    }
    return lo;
}

// 折半定位后整体后移插入，保持主数组按 ISBN 升序
bool bookInsert(const Book& b) {
    if (bookCount >= MAX_BOOK) return false;
    int pos = lowerBoundIsbn(b.isbn);
    for (int i = bookCount; i > pos; --i) books[i] = books[i - 1];
    books[pos] = b;
    ++bookCount;
    return true;
}

bool readerInsert(const Reader& r) {
    if (readerCount >= MAX_READER) return false;
    int pos = lowerBoundId(r.id);
    for (int i = readerCount; i > pos; --i) readers[i] = readers[i - 1];
    readers[pos] = r;
    ++readerCount;
    return true;
}

// 前移覆盖删除
void bookErase(int pos) {
    if (pos < 0 || pos >= bookCount) return;
    for (int i = pos; i < bookCount - 1; ++i) books[i] = books[i + 1];
    --bookCount;
}

void readerErase(int pos) {
    if (pos < 0 || pos >= readerCount) return;
    for (int i = pos; i < readerCount - 1; ++i) readers[i] = readers[i + 1];
    --readerCount;
}

// =====================================================================
// 五、屏幕暂停
// =====================================================================
void pauseScreen() {
    std::cout << "按回车键继续..." << std::flush;
    char buf[256];
    if (!std::cin.getline(buf, sizeof(buf))) {
        if (std::cin.eof()) g_eof = true;
        else { std::cin.clear(); std::cin.ignore(10000, '\n'); }
    }
}
