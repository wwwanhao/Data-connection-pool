#pragma once
#include <iostream>
// 把代码里所有的 LOG(str) 替换成后面那一大串代码
#define LOG(str) \
    std::cout << __FILE__ << ":" << __LINE__ << " " << __TIMESTAMP__ << " : " << str << std::endl;
//__FILE__ 会被替换成当前代码所在的行号
//__LINE__ 会被替换成当前代码所在的行号
//__TIMESTAMP__ 会被替换成当前文件最后一次修改的时间。