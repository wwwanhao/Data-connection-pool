#include "connection_pool.h"
connection_pool *connection_pool::get_conneciton_pool()
{
    static connection_pool pool;
    return &pool;
}

// 从连接池队列中中获取一个空闲的连接
shared_ptr<connection> connection_pool::get_connection()
{
    unique_lock<mutex> lock(queue_mutex);
    while (connection_queue.empty())
    {
        // wait_for 会让当前线程挂起，解锁，等待。
        // 如果在 timeout 时间内有了连接（被 notify），就醒来拿。
        // 如果超时了还没连接，就返回 cv_status::timeout
        // 参数1: 锁 (必须是 unique_lock)，参数2: 等待时长
        cv_status status = cv.wait_for(lock, chrono::milliseconds(connect_timeout));
        if (status == cv_status::timeout)
        {
            if (connection_queue.empty())
            {
                LOG("Get connection timeout...");
                return nullptr; // 超时了还是空的，返回空指针
            }
        }
    }

    if (connection_queue.empty())
    {
        cv.notify_all();
    }

    // shared_ptr的默认行为是引用计数变0时，调用delete销毁我管理的指针
    connection *p = connection_queue.front();
    connection_queue.pop();
    if (p == nullptr)
    {
        LOG("严重的 Bug：队列里竟然有空指针！");
    }

    // shared_ptr 裸指针和控制块指针组成，控制块存了引用计数，弱引用计数，删除器
    // 检查控制块里的引用计数，是 0，看看控制块里有没有存 “自定义删除器”？
    // 有：调用lambda，把裸指针传给它。（注意：此时内存没有释放，全看你的函数怎么写）。
    // 没有：调用默认的 delete。
    shared_ptr<connection> sp(p, [&](connection *pconn)
                              {
        unique_lock<mutex>lock(queue_mutex);
        pconn->refreshAliveTime();
        connection_queue.push(pconn); 
        cv.notify_all(); });

    return sp;
}

connection_pool::~connection_pool()
{
    unique_lock<mutex> lock(queue_mutex);
    while (!connection_queue.empty())
    {
        connection *p = connection_queue.front();
        connection_queue.pop();

        delete p;
    }
}

// 初始化连接池
connection_pool::connection_pool()
{
    if (!load_configfile())
    {
        LOG("配置文件加载失败");
        return;
    }
    // --- 监控打印 ---
    cout << "DEBUG: 计划创建连接数 initSize = " << init_size << endl;

    for (int i = 0; i < init_size; i++)
    {
        connection *p = new connection();
        p->connect(ip, port, username, password, dbname);
        p->refreshAliveTime();
        connection_queue.push(p);
        connect_count++;
    }

    // 如果队列空了，生产者线程会自动醒来创建新的连接，直到达到 max_size。
    thread produce([&]()
                   { this->produce_conn_task(); });
    // t销毁之前要detach(守护线程,不在意t的内部)或者join(等待线程结束)
    // 单例模式可以直接写detach
    produce.detach();

    thread scanner([&]()
                   { this->scanner_conn_task(); });
    scanner.detach();
}

void connection_pool::produce_conn_task()
{
    for (;;)
    {
        // 构造时自动调用queue_mutex.lock(),
        // 析构时(出了作用域)自动调用queue_mutex.unlock()
        unique_lock<mutex> lock(queue_mutex);

        // 如果队列不为空，说明还有连接可用，生产者就休息
        while (!connection_queue.empty())
        {
            // 解锁（立刻调用 lock.unlock()，睡觉前必须交出钥匙）
            //->休眠（没出循环，继续睡觉）
            //->被唤醒后重新加锁（自动尝试再次 lock.lock()）
            cv.wait(lock);
        }

        if (connect_count < max_size)
        {
            connection *p = new connection();
            p->connect(ip, port, username, password, dbname);
            p->refreshAliveTime(); // 记录创建时间

            connection_queue.push(p);
            connect_count++;

            // 把所有正在cv.wait()上休眠的线程都唤醒。根据外部条件判断自己是生产者还是消费者
            cv.notify_all();
        }
    }
}

void connection_pool::scanner_conn_task()
{
    for (;;)
    {
        this_thread::sleep_for(chrono::milliseconds(max_idle_time));
        unique_lock<mutex> lock(queue_mutex);
        while (connect_count > init_size)
        {
            connection *p = connection_queue.front();
            if (p->getAliveTime() >= max_idle_time)
            {
                LOG("Host idle connection released!");
                connection_queue.pop();
                delete p;
                connect_count--;
            }
            else
            {
                // 因为队列是先进先出。
                // 如果队头连接都没超时，那后面的更没超时。
                // 所以直接跳出循环，本次扫描结束。
                break;
            }
        }
    }
}

// 从配置文件中读取数据
bool connection_pool::load_configfile()
{
    ifstream pf("D:\\Code_all\\Connectio-pool-Cpp\\mysql.ini");
    if (!pf.is_open())
    {
        LOG("mysql.ini file is not exist!");
        return false;
    }
    string line;
    while (getline(pf, line))
    {
        if (line.empty())
            continue;
        int idx = line.find('=');
        if (idx == -1)
            continue;
        // substr(起始位置, 长度)
        string key = line.substr(0, idx);
        string value = line.substr(idx + 1);
        if (!value.empty() && value.back() == '\r')
        {
            value.pop_back();
        }
        if (key == "ip")
        {
            ip = value;
        }
        else if (key == "port")
        {
            port = stoi(value);
        }
        else if (key == "username")
        {
            username = value;
        }
        else if (key == "password")
        {
            password = value;
        }
        else if (key == "dbname")
        {
            dbname = value;
        }
        else if (key == "init_size")
        {
            init_size = stoi(value);
        }
        else if (key == "max_size")
        {
            max_size = stoi(value);
        }
        else if (key == "max_idle_time")
        {
            max_idle_time = stoi(value);
        }
        else if (key == "connect_timeout")
        {
            connect_timeout = stoi(value);
        }
    }
    return true;
}