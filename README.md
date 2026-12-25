# prism-mw (Modern C++23)

[![Build, Test & Release Packages](https://github.com/denleyhsiao/prism-mw/actions/workflows/ci-and-release.yml/badge.svg?branch=master)](https://github.com/denleyhsiao/prism-mw/actions/workflows/ci-and-release.yml)
[![GitHub Release](https://img.shields.io/github/v/release/denleyhsiao/prism-mw)](https://github.com/denleyhsiao/prism-mw/releases)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-00599C.svg)](https://en.cppreference.com/w/cpp/23)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

现代 **C++23** 跨平台重构实现的 **prism-mw** —— 面向资源受限与分布式系统的**架构风格感知中间件**（源自 IEEE TSE 2005 经典论文 *"A Style-Aware Architectural Middleware for Resource-Constrained, Distributed Systems"*）。

- **零外部第三方依赖**：核心基础库仅依赖 C++23 标准库与系统原生线程/网络库（POSIX Threads/Sockets 或 Windows Winsock2）。
- **基础库与测试/示例完全解耦**：作为依赖引入时默认不编译测试与示例，无需安装 GoogleTest；同时支持 `test/` 与 `example/` 作为独立 CMake 工程针对已安装的 SDK 构建。
- **开箱即用的跨平台预编译包**：通过 GitHub Actions 自动生成 **Linux (`x86_64` / `arm64`)**、**macOS (`arm64` / `x86_64`)** 与 **Windows (`x86_64`)** 可下载 SDK 压缩包。

---

## 核心价值

Prism-MW 出自 USC/UCI 软件架构学派（Nenad Medvidović 团队，与 REST 提出者 Roy Fielding 同源，属于 C2 架构风格的演进产物），核心价值体现在以下三方面：

1. **用代码原语消除“架构漂移（Architectural Drift）”**：将 `Component`（组件）、`Connector`（连接器）、`Port`（交互端口）和 `ArchitectureStyle`（如禁止两个 Client 直连、要求 C2 组件必须经由连接器解耦）转化为代码中的一等公民与可强制校验的拓扑守卫，避免系统实现退化为混乱的类间直接耦合。
2. **`Brick`（拓扑逻辑）与 `Scaffold`（执行策略）彻底正交**：业务组件与连接器完全不感知底层线程模型与调度机制——无论是单线程还是线程池、FIFO 还是 EDF 实时截止期队列、进程内内存转发还是跨进程 Socket 传输，均可独立装配与替换，是理解插件微内核、仿真框架和解耦中间件设计的经典范本。
3. **现代 C++ 参考实现的稀缺性**：论文原始代码停留在 2001 年的 Windows CE MFC 与早期 Java 1.4，现代环境早已无法直接编译。本项目提供了一套零第三方依赖、纯现代 C++23 的完整可运行参考实现，便于软件架构教学、论文实验复现及中小型进程内事件拓扑原型验证。

## 局限性

Prism-MW 诞生于 2003–2005 年的早期掌上设备时代，以现代工业级系统的生产标准衡量，存在以下局限性：

1. **运行时弱类型事件契约**：事件采用字符串名称与字符串 Key-Value 参数字典（`Event("Add")` + `get_parameter<int>("left")`）传递载荷，缺少编译期接口字段检查，也无法获得静态内存布局与零拷贝优势；在大型团队协作中不如强类型 IDL 或编译期结构体安全。
2. **中心化锁队列的吞吐与延迟上限**：默认基于 `std::mutex` + `std::condition_variable` 的有界环形队列在常规业务吞吐下简洁可靠，但在超高频、微秒级确定性低延迟场景下存在锁竞争开销，不及无锁队列（Lock-free Ring Buffer）、工作窃取（Work-Stealing）Actor 邮箱或共享内存零拷贝（SHM）。
3. **分布式生产能力仅处于原型级**：内置的 `SocketDistribution` 旨在验证论文“位置透明与分布式端口扩展”机制，未覆盖现代分布式生产环境所需的自动服务发现、断线重连与背压（Backpressure）、TLS 安全认证、跨语言生态及可观测性（OpenTelemetry）。

## 更成熟方案

若用于实际工业生产环境，建议根据具体业务场景优先选用以下经过大规模生产验证的现代开源方案：

| 应用场景 | 更成熟的现代方案 | 相比 prism-mw 的核心优势 |
| :--- | :--- | :--- |
| **边缘计算 / 物联网 / 异构分布式设备**<br>*（最贴近论文 "Small-and-Many" 场景）* | **[Eclipse Zenoh](https://zenoh.io/)** | 专为从 MCU 单片机到边缘网关再到云端设计；极低资源开销，原生支持断网容错、任意拓扑路由与自动节点发现。 |
| **机器人 / 自动驾驶 / 工业实时系统** | **ROS 2 (CycloneDDS / Fast DDS)** + **[Eclipse iceoryx](https://iceoryx.io/)** | 强类型 IDL 契约、完善的实时与可靠性 QoS 策略；iceoryx 支持进程间共享内存**真零拷贝**通信。 |
| **C++ 进程内与跨节点并发组件模型** | **[CAF (C++ Actor Framework)](https://actor-framework.org/)** / **[SObjectizer](https://stiffstream.com/en/products/sobjectizer.html)** | 原生现代 C++ 强类型消息匹配；SObjectizer 极轻量且稳定，适合单机多线程组件解耦；CAF 支持网络位置透明的分布式 Actor。 |
| **超轻量跨进程拓扑连接器** | **[NNG (nanomsg-next-gen)](https://nng.nanomsg.org/)** / **ZeroMQ** | 将 Req/Rep、Pub/Sub、Pipeline（Pipe-and-Filter）、Bus/Survey 等连接器通信模式打磨到了工业级高可靠，自带重连与流控背压。 |
| **硬实时 / MCU 级受限嵌入式** | **[QP/C++](https://www.state-machine.com/qpcpp)** / **[ETL](https://www.etlcpp.com/)** | 确定性主动对象（Active Object）与事件驱动状态机，支持全程零堆内存分配（Zero-heap）。 |

---

## 目录结构

```text
prism-mw/
├── CMakeLists.txt              # 核心基础库 CMake 构建、install 导出与 CPack 打包配置
├── Dockerfile                  # 多阶段 Docker 构建（builder / export / sdk / runtime）
├── docker-compose.yml          # 容器化示例运行与开发容器编排配置
├── cmake/
│   └── prism-mwConfig.cmake.in # find_package(prism-mw) CMake 包配置模板
├── include/prism-mw/           # 公共头文件（单一聚合头 prism-mw/prism-mw.hpp）
├── src/                        # 现代 C++23 核心实现源码（无任何遗留平台代码）
├── example/                    # 可独立构建的示例工程（StaticDemo / BorderDemo / StyleDemo）
├── test/                       # 可独立构建的 GoogleTest 单元测试与并发集成测试工程
├── script/
│   ├── build_and_test.sh       # 本地一键构建与测试脚本
│   └── docker_build.sh         # Docker 一键构建、运行示例与导出 Linux 预编译包脚本
├── .github/workflows/
│   └── ci-and-release.yml      # 多平台 CI 验证、产物上传与 Tag 自动发版工作流
├── doc/                        # Prism-MW 原始学术论文与胶片文献
└── legacy/                     # 2001 年原始 Windows CE / MFC C++ 1.0 历史归档源码
```

---

## 获取与集成方式

### 方式 1：下载预编译包 + `find_package`（推荐）

从本仓库的 **GitHub Releases**（或 GitHub Actions 构建产物 Artifacts）下载对应平台的压缩包（如 `prism-mw-2.0.0-macos-arm64.tar.gz`、`prism-mw-2.0.0-linux-x86_64.tar.gz` 或 `prism-mw-2.0.0-windows-x86_64.zip`）并解压至任意目录（例如 `/opt/prism-mw`）：

在你的业务工程 `CMakeLists.txt` 中：

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_app LANGUAGES CXX)

find_package(prism-mw 2.0 CONFIG REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE prism-mw::prism-mw)
```

配置并构建业务工程：

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/opt/prism-mw
cmake --build build -j
```

### 方式 2：使用 CMake `FetchContent` 在线集成

当作为子依赖被拉取时，`prism-mw` 会自动关闭测试、示例与安装目标，**零 GoogleTest 依赖**：

```cmake
include(FetchContent)
FetchContent_Declare(
  prism-mw
  GIT_REPOSITORY https://github.com/denleyhsiao/prism-mw.git
  GIT_TAG        master # 或指定发版 Tag，如 v2.0.0
)
FetchContent_MakeAvailable(prism-mw)

target_link_libraries(my_app PRIVATE prism-mw::prism-mw)
```

### 方式 3：Git Submodule / `add_subdirectory`

```cmake
add_subdirectory(third_party/prism-mw)
target_link_libraries(my_app PRIVATE prism-mw::prism-mw)
```

### 方式 4：源码编译、安装与本地打包

```bash
# 1. 仅编译基础库与示例（无需安装 GoogleTest）
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# 2. 安装到指定前缀目录
cmake --install build --prefix ./dist

# 3. 生成当前平台的可分发压缩包 (.tar.gz / .zip)
cpack --config build/CPackConfig.cmake -C Release
```

---

## 快速上手示例

只需包含统一聚合头文件 `#include <prism-mw/prism-mw.hpp>`（注：C++ 标识符不允许连字符，因此 C++ 命名空间为 `prism_mw`）。

### 1. C2 架构风格（异步组件 + 连接器总线 + 监控脚手架）

```cpp
#include <prism-mw/prism-mw.hpp>
#include <iostream>

using namespace prism_mw;

class WorkerImpl final : public AbstractImplementation {
public:
  void handle(const Event& evt) override {
    if (evt.type() == EventType::Request && evt.name() == "Add") {
      auto a = evt.get_parameter<int>("a").value_or(0);
      auto b = evt.get_parameter<int>("b").value_or(0);

      Event reply("Result", EventType::Reply);
      reply.set_correlation_id(evt.id());
      reply.set_parameter("sum", a + b);
      send(reply);
    }
  }
};

int main() {
  // 创建带 128 容量环形队列、4 个工作线程及频率监控器的运行时脚手架
  auto scaffold = Scaffold::create_default(128, 4, /*enable_monitor=*/true);

  // 创建 C2 风格架构（自动禁止两个组件不经连接器直接焊接）
  auto arch = StyleFactory::generate_architecture("CalcArch", ArchitectureStyle::C2);
  arch->set_scaffold(scaffold);

  auto caller = StyleFactory::generate_component("Caller", BrickStyle::C2Component);
  caller->set_synchronism(std::make_shared<CompSynchronism>());
  auto worker = StyleFactory::generate_component(
      "Worker", BrickStyle::C2Component, std::make_unique<WorkerImpl>());
  auto bus = StyleFactory::generate_connector("C2Bus", BrickStyle::C2Connector);

  arch->add(caller);
  arch->add(worker);
  arch->add(bus);

  arch->weld(*caller, *bus);
  arch->weld(*bus, *worker);

  scaffold->start();
  arch->start();

  Event req("Add", EventType::Request);
  req.set_parameter("a", 18);
  req.set_parameter("b", 24);

  if (auto reply = caller->send_request_sync(req)) {
    std::cout << "Result = " << reply->get_parameter<int>("sum").value_or(0) << "\n";
  }

  arch->stop();
  scaffold->shutdown();
}
```

### 2. Client-Server 架构风格与拓扑规则校验

```cpp
auto arch = StyleFactory::generate_architecture("CS", ArchitectureStyle::ClientServer);
auto client1 = StyleFactory::generate_component("client1", BrickStyle::Client);
auto client2 = StyleFactory::generate_component("client2", BrickStyle::Client);
auto server  = StyleFactory::generate_component("server", BrickStyle::Server,
                                                std::make_unique<MyServerImpl>());

arch->add(client1);
arch->add(client2);
arch->add(server);

arch->weld(*client1, *server); // OK
// arch->weld(*client1, *client2); // 抛出 TopologyViolationError：禁止 Client 直连 Client
```

### 3. 跨进程 / 跨主机分布式端口（`ExtensiblePort` + `SocketDistribution`）

无需改动业务组件代码，仅将本地 `Port` 替换为挂载了 `SocketDistribution` 的 `ExtensiblePort` 即可跨越地址空间透明传输事件：

```cpp
// 服务端地址空间：监听 TCP 9000 端口
auto srv_dist = SocketDistribution::create_server(9000, "0.0.0.0");
server_comp->add_port(std::make_shared<ExtensiblePort>("SrvReplyPort", PortType::Reply, srv_dist));

// 客户端地址空间：连接服务端 TCP 端口
auto cli_dist = SocketDistribution::create_client("127.0.0.1", 9000);
client_comp->add_port(std::make_shared<ExtensiblePort>("CliReqPort", PortType::Request, cli_dist));
```

完整可运行代码见 [example/static_demo.cpp](example/static_demo.cpp)、[example/client_server_style_demo.cpp](example/client_server_style_demo.cpp) 和 [example/border_demo.cpp](example/border_demo.cpp)。

---

## CMake 构建选项参考

| 选项名 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `PRISM_MW_BUILD_SHARED` | `OFF` | 构建动态库（`.so` / `.dylib` / `.dll`）；默认构建静态库 `libprism-mw.a` |
| `PRISM_MW_BUILD_EXAMPLES` | 顶层构建为 `ON`，子项目为 `OFF` | 是否编译 `example/` 下的三个示例可执行程序 |
| `PRISM_MW_BUILD_TESTS` | `OFF` | 是否编译 `test/` 单元测试（开启后自动查找系统 GTest 或按需拉取） |
| `PRISM_MW_FETCH_GTEST` | `ON` | 开启测试且系统未安装 GTest 时，自动通过 `FetchContent` 获取 GTest v1.14.0 |
| `PRISM_MW_INSTALL` | 顶层构建为 `ON`，子项目为 `OFF` | 是否生成 `cmake --install` 与 `CPack` 打包规则 |
| `PRISM_MW_INSTALL_EXAMPLES` | `OFF` | 执行 `install` / `cpack` 时是否将示例可执行文件一并打包进 `bin/` |

---

## 运行单元测试与弱耦合独立验证

### 1. 本地开发一键编译并运行测试

```bash
./script/build_and_test.sh
```

### 2. 测试/示例工程与基础库完全分离构建

`test/` 与 `example/` 均设计为独立的外部消费者工程，可直接针对安装后的 SDK 目录独立配置与编译：

```bash
# 第一步：仅构建并安装纯净基础库
cmake -S . -B build-lib -DPRISM_MW_BUILD_EXAMPLES=OFF -DPRISM_MW_BUILD_TESTS=OFF
cmake --build build-lib -j
cmake --install build-lib --prefix /tmp/prism-mw-sdk

# 第二步：将 test/ 作为独立项目针对已安装 SDK 构建运行
cmake -S test -B build-test -DCMAKE_PREFIX_PATH=/tmp/prism-mw-sdk
cmake --build build-test -j
ctest --test-dir build-test --output-on-failure

# 第三步：将 example/ 作为独立项目针对已安装 SDK 构建运行
cmake -S example -B build-example -DCMAKE_PREFIX_PATH=/tmp/prism-mw-sdk
cmake --build build-example -j
./build-example/prism-mw-static-demo
```

---

## Docker 构建与容器化使用

项目内置多阶段 [Dockerfile](Dockerfile)（包含 `builder`、`export`、`sdk`、`runtime` 四个构建阶段），无需在宿主机安装任何 C++ 工具链或 GoogleTest 即可完成编译、单测、示例运行与 Linux SDK 预编译包导出。

### 1. 一键脚本运行或导出（推荐）

```bash
# 构建镜像（构建过程中自动运行全量单元测试）并依次运行三个示例容器
./script/docker_build.sh --run

# 在 macOS / Windows / Linux 上直接导出 Linux 预编译 SDK 压缩包到 ./dist/
./script/docker_build.sh --export

# 构建预装好 prism-mw SDK 与 CMake/G++ 工具链的开发基础镜像 (prism-mw:sdk)
./script/docker_build.sh --sdk
```

### 2. 原生 Docker / Docker Compose 命令

```bash
# 构建极简运行时镜像并运行不同示例（含跨地址空间 TCP 回环 BorderDemo）
docker build -t prism-mw .
docker run --rm prism-mw prism-mw-static-demo
docker run --rm prism-mw prism-mw-style-demo
docker run --rm prism-mw prism-mw-border-demo

# 使用 Docker Compose 运行指定服务或进入 SDK 交互开发环境
docker compose run --rm border-demo
docker compose run --rm sdk-dev
```

### 3. 直接拉取 GHCR 预构建镜像或基于 `sdk` 镜像构建下游业务应用

推送 `v*` 标签发版后，CI 会自动向 GitHub Container Registry 推送支持 `linux/amd64` 与 `linux/arm64` 的多架构镜像：

```bash
# 直接运行预构建运行时镜像中的示例
docker run --rm ghcr.io/denleyhsiao/prism-mw:latest prism-mw-static-demo
```

也可以直接基于本地构建的 `prism-mw:sdk` 或 GHCR 上的 `ghcr.io/denleyhsiao/prism-mw:sdk` 构建下游业务应用：

```dockerfile
FROM ghcr.io/denleyhsiao/prism-mw:sdk
WORKDIR /app
COPY . .
# 镜像内 /usr/local 已预装 prism-mw，直接 find_package(prism-mw CONFIG REQUIRED) 即可
RUN cmake -S . -B build -G Ninja && cmake --build build
```

---

## GitHub Actions 多平台自动构建与发版

工作流配置文件位于 [.github/workflows/ci-and-release.yml](.github/workflows/ci-and-release.yml)：

1. **日常推送 / PR / 手动触发 (`workflow_dispatch`)**：
   自动在 5 个目标平台矩阵上完成编译、单元测试（`macos-arm64` 在 `macos-15-intel` 上交叉编译）、SDK 独立消费验证与 Docker 多阶段镜像冒烟测试，并在 Actions 页面生成可下载的预编译包 Artifacts：
   - `prism-mw-<ver>-linux-x86_64.tar.gz`
   - `prism-mw-<ver>-linux-arm64.tar.gz`
   - `prism-mw-<ver>-macos-arm64.tar.gz`
   - `prism-mw-<ver>-macos-x86_64.tar.gz`
   - `prism-mw-<ver>-windows-x86_64.zip`
2. **正式发版（推送 `v*` 标签）**：
   ```bash
   git tag v2.0.0
   git push origin v2.0.0
   ```
   推送标签后，GitHub Actions 会自动汇总所有平台安装包并生成 `SHA256SUMS.txt` 校验文件，自动创建包含下载链接与变更日志的 **GitHub Release**，并向 GHCR 推送 `linux/amd64` / `linux/arm64` 多架构运行时镜像（`:<ver>` / `:latest`）与 SDK 开发镜像（`:<ver>-sdk` / `:sdk`）。

---

## 核心参考文献

* S. Malek, M. Mikic-Rakic, and N. Medvidovic, *"A Style-Aware Architectural Middleware for Resource-Constrained, Distributed Systems"*, IEEE Transactions on Software Engineering (TSE), Vol. 31, No. 3, March 2005.
* M. Mikic-Rakic and N. Medvidovic, *"Software Architectural Support for Disconnected Operation in Highly Distributed Environments"*, CBSE / WADS 2004.
