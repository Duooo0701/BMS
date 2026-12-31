// stat.h —— 统计查询模块对外函数（实现见 stat.cpp）
#ifndef STAT_H
#define STAT_H

#include "common.h"

void statMenu();
void statTopN();            // 图书借阅排行 Top N
void statOverdueList();     // 超期未还清单与合计罚款
void statBasic();           // 计数、最大、最小、平均
int  countByStatus(int status);

#endif // STAT_H
