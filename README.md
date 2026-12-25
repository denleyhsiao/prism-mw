# Prism-MW (Modern C++23)

现代 C++23 迁移实现的 **Prism-MW**（*A Style-Aware Architectural Middleware for Resource-Constrained, Distributed Systems*, IEEE TSE 2005）。

仓库同时保留了早期 Windows CE / MFC 原始参考源码（`src/FWDLL`、`src/StaticDemo`、`src/BorderDemo`）与论文文献（`doc/`），并在 `include/prism_mw/` 与 `src/prism_mw/` 下提供了零平台耦合、线程安全的现代 C++23 实现。

## 核心架构模块

对齐 IEEE TSE 2005 论文 Figure 2 UML 类图设计：

- **基础类型与事件 (`types.hpp`, `address.hpp`, `event.hpp`)**
  - `Address`：`constexpr` 值语义，`<=>` 比较，支持点分四段式地址解析与格式化。
  - `Event` / `ExtensibleEvent`：基于 `std::any` 与透明字符串比较器的类型安全参数表，内置二进制帧序列化 `serialize()` / `deserialize()`。
- **解耦运行时脚手架 (`scaffold.hpp`, `fifo_scheduler.hpp`, `edf_scheduler.hpp`, `round_robin_dispatcher.hpp`, `monitor.hpp`)**
  - `FIFOScheduler`：有界环形缓冲区阻塞队列，支持动态扩容与优雅停机唤醒。
  - `EDFScheduler`：按实时截止期优先（Earliest-Deadline-First）调度的优先级队列。
  - `RoundRobinDispatcher`：可调大小的牧羊线程池（Shepherd Thread Pool），支持 `start()` / `stop()`（暂停恢复）/ `shutdown()`（安全汇合退出）。
  - `EvtFrequencyMonitor`：基于读写锁的组件事件发送与处理频率监控器。
- **核心架构原语 (`brick.hpp`, `port.hpp`, `component.hpp`, `connector.hpp`, `architecture.hpp`)**
  - `Brick`、`Port`（`Request` / `Reply` / `Peer` 端口配对焊接）、`Component`（支持 `AbstractImplementation` 动态行为热替换与子类化双模式）、`Connector`（同线程高效转发）、`Architecture`（动态装配 `add` / `remove` / `weld` / `unweld`）。
- **风格感知与分布式扩展 (`extensible.hpp`, `socket_distribution.hpp`)**
  - `StyleFactory` 与拓扑守卫：`C2Topology`、`ClientServerTopology`、`PipeAndFilterTopology`、`P2PTopology`。
  - `CompSynchronism`：支持 Client-Server 风格下带关联 ID 的多线程同步请求-响应等待。
  - `ExtensiblePort` + `SocketDistribution`：基于 POSIX TCP Socket 的跨地址空间透明事件传输（`DistributionEnabledPort`）。

## 编译与测试

要求：CMake 3.20+，支持 C++20/C++23 的编译器（Clang 14+ / GCC 11+ / MSVC 19.30+），GoogleTest。

```bash
./script/build_and_test.sh
```

或手动构建并运行示例：

```bash
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure

# 运行迁移后的示例程序
./build/example/prism_static_demo
./build/example/prism_style_demo
./build/example/prism_border_demo
```
