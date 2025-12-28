// 实现连接池的功能模块
#include <iostream>
#include <string>
#include <queue>
#include "connection.h"
#include <memory>
#include <atomic>
#include <vector>
#include <thread>
#include <ctime>
#include <chrono>
#include <condition_variable>
using namespace std;
// RAII (资源获取即初始化)
class connection_pool
{
public:
    // C++11 保证了静态局部变量的初始化是线程安全的.只有第一次运行到这行时，才会调用私有的构造函数
    // 解释：C++11 标准规定：如果当变量在初始化的时候，并发同时进入声明语句，并发线程将会阻塞等待初始化结束。
    static connection_pool *get_conneciton_pool();

    // 1.unique_ptr出了作用域会自动 delete掉这个连接。但我们不想让它被 delete，我们希望它被还回队列
    // 2.shared_ptr有自定义删除器,“当引用计数变为 0 时，不要 delete 也就是不要删掉对象，而是执行一段我指定的代码”.
    shared_ptr<connection> get_connection(); // 消费者模型

    void scanner_conn_task();
    ~connection_pool(); // 析构函数

private:
    connection_pool();        // 单例 构造函数私有化
    void produce_conn_task(); // 运行在独立的线程中，负责生产新连接

private:
    bool load_configfile();
    string ip;           // ip地址
    unsigned short port; // 端口话
    string username;     // 用户名
    string password;     // 登陆密码
    string dbname;
    int init_size;            // 连接池初始连接量
    int max_size;             // 连接池最大连接量
    int max_idle_time;        // 连接池最大空闲时间
    int connect_timeout;      // 连接池获取连接的超时时间
    atomic_int connect_count; // 记录当前一共创建了多少个连接
    // 硬件层面会保证这读、改、写会像一个整体一样执行。
    queue<connection *> connection_queue; // 存储mysql连接的队列
    mutex queue_mutex;                    // 维护连接队列的线程安全互斥锁
    condition_variable cv;                // 条件变量,C++ 编译器会自动调用std::condition_variable类的构造函数
};