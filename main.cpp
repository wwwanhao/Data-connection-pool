#include <iostream>
#include <windows.h>
#include "connection.h"
#include "connection_pool.h"
#include "db_password.h"
using namespace std;
using namespace chrono;

void init_test()
{
    connection conn;
    string ip = "127.0.0.1";
    unsigned short port = 3306;
    string user = "root";
    const string password = poolDatabasePassword();
    string dbname = "connect_pool";
    if (conn.connect(ip, port, user, password, dbname))
    {
        string new_name = "李四";
        int new_age = 19;
        string sql = "insert into user(name,age) values('" + new_name + "'," + to_string(new_age) + ")";
        cout << "即将执行 SQL: " << sql << endl;
        conn.update(sql);
    }
    else
    {
        cout << "连接数据库失败，请检查密码或端口！" << endl;
    }
}

void pressure_test(int req_size, int thread_num)
{
    int req_press_thread = req_size / thread_num;
    vector<thread> vec;
    auto start = high_resolution_clock::now();
    for (int i = 0; i < thread_num; i++)
    {
        // vec里存的是thread，而循环创建时间极短，所以emplace_back的lambda是并发执行的
        vec.emplace_back([&]()
                         {
            for(int j=0;j<req_press_thread;j++)
            {
                connection_pool* p=connection_pool::get_conneciton_pool();
                shared_ptr<connection>sp=p->get_connection();
                if(sp!=nullptr)
                {
                    string sql="insert into user(name, age) values('Stress_Test', 20)";
                    sp->update(sql);
                }
                else
                {
                    printf("错误：获取连接失败！\n"); 
                }
            } });
    }

    // 先创建完，再统一等待
    for (auto &v : vec)
    {
        v.join(); // join是阻塞等待
    }
    auto end = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end - start);

    cout << "数据量: " << req_size
         << " | 线程数: " << thread_num
         << " | 耗时: " << duration.count() << " ms" << endl;
}

int main(int argc, char const *argv[])
try
{
    SetConsoleOutputCP(65001);

    // init_test();

    // 单例模式：禁止外部创建，只能内部控制,使用静态变量创建
    connection_pool *pool = connection_pool::get_conneciton_pool();
    cout << "--- 正在初始化连接池，请稍候 ---" << endl;
    this_thread::sleep_for(chrono::seconds(2));

    shared_ptr<connection> sp = pool->get_connection();
    if (sp)
    {
        sp->update("TRUNCATE TABLE user");
    }

    cout << "--- 开始压力测试 ---" << endl;

    pressure_test(1000, 1);
    pressure_test(1000, 3);
    cout << "-----------------------" << endl;

    pressure_test(5000, 1);
    pressure_test(5000, 3);
    cout << "-----------------------" << endl;

    pressure_test(10000, 1);
    pressure_test(10000, 3);
    cout << "-----------------------" << endl;

    return 0;
}
catch (const std::runtime_error &error)
{
    cerr << error.what() << endl;
    return EXIT_FAILURE;
}
