<h1 align="center">MySQL 连接池</h1>

<p align="center"><strong>Database Connection Pool</strong>　·　C++ 实践 04 / 04</p>

<p align="center">
  <img alt="C++" src="https://img.shields.io/badge/C%2B%2B-2467A8?style=flat">
  <img alt="Windows" src="https://img.shields.io/badge/Windows-44648C?style=flat">
  <img alt="MySQL" src="https://img.shields.io/badge/MySQL-067E7C?style=flat">
  <img alt="RAII" src="https://img.shields.io/badge/RAII-6855AA?style=flat">
</p>

调用方用完 MySQL 连接后，怎样让下一次请求继续使用它？这个练习把连接的使用期限交给 `shared_ptr` 管理。最后一份引用释放时，自定义删除器把连接放回空闲队列。

> [!WARNING]
> [main.cpp](main.cpp) 启动压测前会执行 `TRUNCATE TABLE user`，清空目标表中的全部记录。请只使用本机独立、可丢弃的测试数据库，并在运行前核对实际加载的配置文件。不要连接业务库或共用数据库。

## 一条连接的生命周期

```mermaid
flowchart LR
    A["生产线程<br/>按需建连"] --> B[("空闲连接队列")]
    B -->|"借出"| C["业务线程<br/>shared_ptr"]
    C -->|"引用归零"| D["自定义删除器"]
    D -->|"归还"| B
    B -->|"扫描"| F["扫描线程<br/>回收空闲连接"]
    class A,F aux
    class B,D core
    class C ingress
    classDef ingress fill:#E7F1FF,stroke:#669DE1,color:#103F76,stroke-width:1.4px
    classDef core fill:#E5F7F6,stroke:#42A6A4,color:#075554,stroke-width:1.4px
    classDef aux fill:#F0EDFF,stroke:#9685D9,color:#49398D,stroke-width:1.4px
    classDef store fill:#FFF1DD,stroke:#DE9B54,color:#803F0B,stroke-width:1.4px
```

| 阶段 | 当前实现 |
| --- | --- |
| 初始化 | [连接池构造函数](connection_pool.cpp) 读取配置，按 `init_size` 准备连接，启动生产和扫描线程 |
| 借用 | `get_connection()` 取出队首连接。队列空时等待条件变量，超时后若仍为空则返回空指针 |
| 使用 | [connection](connection.cpp) 封装 MySQL C API，提供 `update()` 和 `query()` |
| 归还 | 最后一份 `shared_ptr` 释放时更新计时、重新入队并通知等待者 |
| 扩容与回收 | 生产线程在队列空且总数低于上限时尝试建连。扫描线程检查队首，尝试回收到初始规模 |

## 本地构建

示例使用 `windows.h` 和 `SetConsoleOutputCP`。下面以 **Windows、MSVC 和 MySQL C API** 为例，在已启用 x64 编译工具的 PowerShell 中进入仓库根目录。将 `MYSQL_HOME` 指向本机含有 `include` 和 `lib` 的 MySQL 安装目录。

```powershell
$env:MYSQL_HOME = 'C:\Program Files\MySQL\MySQL Server 8.0'
cl /std:c++17 /EHsc /I"$env:MYSQL_HOME\include" main.cpp connection.cpp connection_pool.cpp /Fe:pool-test.exe /link /LIBPATH:"$env:MYSQL_HOME\lib" libmysql.lib
```

请确认工具链与客户端库的位数一致，运行时能找到 `libmysql.dll`。该命令仅编译，不启动压测。

## 运行前核对

1. 在隔离的测试库准备一张空的 `user` 表。示例会向 `name` 和 `age` 两列写入数据，因此其余列需要有默认值、允许空值或自动生成。
2. 查看 [load_configfile()](connection_pool.cpp)。当前代码读取固定的 Windows 绝对路径，不会自动查找工作目录里的 `mysql.ini`。先在自己的副本中确认路径指向本地测试配置。连接池和单连接示例都只从进程环境变量 `POOL_DB_PASSWORD` 读取密码。未设置或为空时会报错退出，旧配置中的 `password` 字段已停用。
3. 使用每行 `key=value` 的格式，等号两侧不要加空格。下表列出了读取的全部配置项。

| 配置项 | 用途 |
| --- | --- |
| `ip`、`port`、`username`、`dbname` | 测试数据库的地址、账户和库名 |
| `init_size`、`max_size` | 初始连接数、连接总数上限 |
| `connect_timeout` | 队列为空时每次等待的毫秒数 |
| `max_idle_time` | 扫描线程按此值休眠，单位为毫秒。空闲时长的计算另见下文 |

启动前，在专用 PowerShell 会话里用隐藏输入设置测试密码。不要把密码写进配置文件或命令历史。

```powershell
$env:POOL_DB_PASSWORD = [System.Net.NetworkCredential]::new('', (Read-Host '测试库密码' -AsSecureString)).Password
```

确认目标表可以清空后，才在测试环境中运行 `.\pool-test.exe`。测试结束后关闭此会话，或执行 `Remove-Item Env:POOL_DB_PASSWORD`。

## 怎样读压测输出

[pressure_test()](main.cpp) 对 1,000、5,000 和 10,000 三档请求量分别使用 1 个和 3 个线程，打印请求量、线程数和耗时。下表根据循环次数计算，不代表成功写入的行数。

| 标称请求量 | 1 个线程 | 3 个线程 |
| ---: | ---: | ---: |
| 1,000 | 1,000 | 999 |
| 5,000 | 5,000 | 4,998 |
| 10,000 | 10,000 | 9,999 |

每个线程实际循环 `req_size / thread_num` 次，整数除法会舍弃余数。连接获取失败或 SQL 执行失败还会影响最终行数。比较吞吐量时，建议同时记录真实成功数、失败数和耗时。

## 继续完善

- [空闲计时](connection.cpp) 当前使用 `clock()` 差值，刷新时又把差值写回时间字段。可以改用 `steady_clock` 保存归还时刻，再统一换算为毫秒。
- [扫描线程](connection_pool.cpp) 取队首前还需要检查队列是否为空。连接总数超过初始值时，所有连接仍有可能都在使用中。

---

[温成昊](https://github.com/wwwanhao)　/　[集群聊天](https://github.com/wwwanhao/Clustered-Chat-Server) · [网络库](https://github.com/wwwanhao/Muduo-Network-Library) · [线程池](https://github.com/wwwanhao/Thread-pool-Cpp) · **连接池**
