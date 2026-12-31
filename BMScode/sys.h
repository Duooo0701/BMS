// sys.h —— 系统与文件模块对外函数（实现见 sys.cpp）
#ifndef SYS_H
#define SYS_H

#include "common.h"

extern char g_adminPwd[32];      // 系统管理员口令（保存在 admin.cfg，可修改）

void sysMenu();
bool loadAll();
bool loadBooks();
bool loadReaders();
bool loadBorrows();
bool saveAll();
bool saveBooks();
bool saveReaders();
bool saveBorrows();
void initData();
void rebuildData();
void checkFiles();
void changePassword();

#endif // SYS_H
