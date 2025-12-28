#include "connection.h"

using namespace std;
connection::connection()
{
    conn = mysql_init(nullptr);
    if (conn == nullptr)
    {
        LOG("MySQL init error");
    }
}
connection::~connection()
{
    if (conn != nullptr)
    {
        mysql_close(conn);
    }
}
// 刷新建立连接存活的时间
void connection::refreshAliveTime()
{
    alive_time = getAliveTime();
}

long long connection::getAliveTime()
{
    // clock() 是当前时间
    // _alivetime 是上次刷新时间
    // 两者相减，就是空闲了多少个 tick
    // 所以结果单位是：毫秒
    return clock() - alive_time;
}

bool connection::connect(string ip, unsigned short port, string user, string password, string dbname)
{
    // 真正的连接建立过程
    //  mysql_real_connect 是最核心的函数
    //  参数1: conn      -> 刚才构造函数里初始化的那个句柄
    //  参数2: host      -> IP地址 (需要把 string 转成 C 风格的 char*，即 .c_str())
    //  参数3: user      -> 用户名
    //  参数4: passwd    -> 密码
    //  参数5: db        -> 数据库名
    //  参数6: port      -> 端口 (int 类型)
    //  参数7: unix_socket -> 通常传 nullptr (我们走 TCP/IP，不走 Unix 域套接字)
    //  参数8: client_flag -> 通常传 0
    MYSQL *p = mysql_real_connect(conn, ip.c_str(), user.c_str(), password.c_str(), dbname.c_str(), port, nullptr, 0);
    if (p == nullptr)
    {
        LOG("Connection failed: " + string(mysql_error(conn)));
        return false;
    }
    mysql_set_character_set(conn, "utf8mb4");

    //   LOG("Connect success to " + dbname);
    return true;
}

bool connection::update(string sql)
{
    // mysql_query 是最通用的执行 SQL 的函数
    // 参数1: conn -> 我们的“档案袋”，表示要在哪个连接上执行
    // 参数2: sql.c_str() -> 把 C++ string 转成 C 语言字符串
    // 返回值: 0 表示成功，非 0 表示失败

    if (conn == nullptr)
    {
        LOG("Error: conn is nullptr!");
        return false;
    }

    if (mysql_query(conn, sql.c_str()))
    {
        LOG("Update failed: " + string(mysql_error(conn)));
        return false;
    }
    // LOG("Update success: " + sql);
    return true;
}

MYSQL_RES *connection::query(string sql)
{
    if (mysql_query(conn, sql.c_str()))
    {
        LOG("Query failed: " + string(mysql_error(conn)));
        return nullptr;
    }
    // 此时命令发成功了，但数据还在数据库服务器的缓存里，或者还在网络上
    MYSQL_RES *res = mysql_store_result(conn);
    if (res == nullptr)
    {
        LOG("Store result failed: " + string(mysql_error(conn)));
    }
    return res;
}
