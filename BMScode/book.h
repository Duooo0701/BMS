// book.h —— 图书管理模块对外函数（实现见 book.cpp）
#ifndef BOOK_H
#define BOOK_H

#include "common.h"

void bookMenu();
void bookAdd();
void bookModify();
void bookDelete();
void bookFind();
void bookList();
void sortIndex(int* idx, int n, int key, bool desc);   // key: 0书名 1作者 2可借库存 3借阅次数
void bookBorrowOut();
void bookReturnIn();
void bookIncTimes();

#endif // BOOK_H
