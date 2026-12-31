// reader.h —— 读者管理模块对外函数（实现见 reader.cpp）
#ifndef READER_H
#define READER_H

#include "common.h"

void readerMenu();
void readerAdd();
void readerModify();
void readerDelete();
void readerFind();
void readerList();
bool readerCanBorrow(int idx);      // 已借数量 < 最大借阅数
bool readerHasOverdue(int idx);     // 是否存在超期未还记录

#endif // READER_H
