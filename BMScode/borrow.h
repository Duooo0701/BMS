// borrow.h —— 借阅管理模块对外函数（实现见 borrow.cpp）
#ifndef BORROW_H
#define BORROW_H

#include "common.h"

void borrowMenu();
void borrowBook();
void returnBook();
void renewBook();
void borrowQuery();
bool isOverdue(Date due, Date today);   // 当天是否已超过应还日期
void refreshOverdue();                  // 全表刷新超期状态与读者超期标记
int  genRecordId();                     // 取下一个自增记录号

#endif // BORROW_H
