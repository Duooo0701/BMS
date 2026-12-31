// common.h —— 全局数据结构、常量与公共工具函数声明
// 对应设计报告 3.1 数据结构定义、3.4 核心算法、2.7/2.8 提示与校验规范
#ifndef COMMON_H
#define COMMON_H

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <fstream>
#include <iomanip>

// ---------------- 数据结构 ----------------
struct Date { int year, month, day; };            // 未填写时以 0/0/0 表示

struct Book {
    char isbn[20], title[60], author[30], category[20];
    int  totalStock, availStock, borrowTimes;     // 总库存、可借库存、借阅次数
};

struct Reader {
    char id[20], name[20], clazz[30];
    int  borrowed, maxBorrow;                     // 已借数量、最大借阅数
    bool overdue;                                 // 是否存在超期未还
};

struct Borrow {
    int  recordId;                                // 记录号，唯一且自增
    char readerId[20], isbn[20];
    Date borrowDate, dueDate, returnDate;
    int  status;                                  // 0 在借 / 1 已还 / 2 超期
    double fine;                                  // 罚款（元）
    int  renewCount;                              // 续借次数，供可选续借使用
};

// ---------------- 容量与业务常量 ----------------
const int    MAX_BOOK    = 1000;
const int    MAX_READER  = 500;
const int    MAX_BORROW  = 5000;
const int    LOAN_DAYS   = 30;                    // 借期 30 天
const int    RENEW_DAYS  = 15;                    // 续借延长 15 天
const double FINE_PER_DAY = 0.2;                  // 罚款 0.2 元/天
const int    MAX_RETRY   = 3;                     // 同一字段最多重输 3 次
const int    DEFAULT_MAX_BORROW = 5;              // 新增读者默认最大借阅数

const int STATUS_BORROWING = 0;
const int STATUS_RETURNED  = 1;
const int STATUS_OVERDUE   = 2;

// ---------------- 全局结构体数组（定义在 common.cpp） ----------------
extern Book   books[MAX_BOOK];       extern int bookCount;
extern Reader readers[MAX_READER];   extern int readerCount;
extern Borrow borrows[MAX_BORROW];   extern int borrowCount;
extern bool   g_dirty;                            // 脏标记：有改动待保存
extern int    g_nextRecordId;                     // 记录号发生器
extern bool   g_eof;                              // 输入流结束标记

// ---------------- 输入与提示（2.7 / 2.8） ----------------
void initConsole();                                          // Windows 控制台中文编码自适应
bool readLine(char* out, int size);                          // 读取一行并去首尾空白，空行返回 false
bool readText(const char* prompt, const char* fieldName, int maxLen, char* out);
bool readIntRange(const char* prompt, const char* errMsg, int lo, int hi, int* out);
int  readMenuChoice(const char* prompt, int maxOption);      // 合法返回选项，非法返回 -1，EOF 返回 0
bool readStudentId(const char* prompt, char* out);
bool readIsbn(const char* prompt, char* out);
bool readRecordId(const char* prompt, int* out);

// ---------------- 字符串与格式校验 ----------------
void trim(char* s);
void safeCopy(char* dst, int dstSize, const char* src);
bool validStudentId(const char* s);                          // 恰好 12 位数字
bool validIsbn(const char* s);                               // 恰好 13 位数字
void normalizeIsbn(const char* in, char* out);               // 去连字符

// ---------------- 日期工具 ----------------
bool validDate(Date d);
Date today();
bool isLeap(int y);
int  dateToDays(Date d);
Date dateAdd(Date d, int n);
int  overdueDays(Date due, Date today);
double calcFine(int days);
void formatDate(Date d, char* out);                          // yyyy-mm-dd

// ---------------- 折半查找与结构体数组插删 ----------------
int  findBookByIsbn(const char* key);
int  findReaderById(const char* key);
int  findBorrowById(int recordId);
int  lowerBoundIsbn(const char* key);
int  lowerBoundId(const char* key);
bool bookInsert(const Book& b);
bool readerInsert(const Reader& r);
void bookErase(int pos);
void readerErase(int pos);

// ---------------- 屏幕暂停 ----------------
void pauseScreen();

#endif // COMMON_H
