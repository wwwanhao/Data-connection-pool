// 实现与数据库的交互
#pragma once
#include "mysql.h"
#include <string>
#include <queue>
#include <mutex>
#include "public.h"
#include <fstream>
using namespace std;
class connection
{
public:
    connection();
    ~connection();
    connection(const connection &) = delete;
    connection &operator=(const connection &) = delete;
    bool connect(string ip, unsigned short port, string user, string password, string dbname);
    bool update(string sql);
    MYSQL_RES *query(string sql); // MYSQL_RES 负责存储结果
    void refreshAliveTime();
    long long getAliveTime();

private:
private:
    MYSQL *conn;        // 连接句柄,证明“我是谁”
    clock_t alive_time; // 记录进入空闲状态的时间点
};