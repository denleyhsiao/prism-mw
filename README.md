# Prism-MW (Modern C++23)

现代 **C++23** 跨平台重构实现的 **Prism-MW** —— 面向资源受限与分布式系统的**架构风格感知中间件**（源自 IEEE TSE 2005 经典论文 *"A Style-Aware Architectural Middleware for Resource-Constrained, Distributed Systems"*）。

- **零外部第三方依赖**：核心基础库仅依赖 C++23 标准库与系统原生线程/网络库（POSIX Threads/Sockets 或 Windows Winsock2）。
- **基础库与测试/示例完全解耦**：作为依赖引入时默认不编译测试与示例，无需安装 GoogleTest；同时支持 `test/` 与 `example/` 作为独立 CMake 工程针对已安装的 SDK 构建。
- **开箱即用的跨平台预编译包**：通过 GitHub Actions 自动生成 **Linux (`x86_64` / `arm64`)**、**macOS (`arm64` / `x86_64`)** 与 **Windows (`x86_64`)** 可下载 SDK 压缩包。

---

## 目录结构

```text
prism_mw/
├── CMakeLists.txt              # 核心基础库 CMake 构建、install 导出与 CPack 打包配置
├── Dockerfile                  # 多阶段 Docker 构建（builder / export / sdk / runtime）
├── docker-compose.yml          # 容器化示例运行与开发容器编排配置
├── cmake/
│   └── prism_mwConfig.cmake.in # find_package(prism_mw) CMake 包配置模板
├── include/prism_mw/           # 公共头文件（单一聚合头 prism_mw/prism_mw.hpp）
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

从本仓库的 **GitHub Releases**（或 GitHub Actions 构建产物 Artifacts）下载对应平台的压缩包（如 `prism_mw-2.0.0-macos-arm64.tar.gz`、`prism_mw-2.0.0-linux-x86_64.tar.gz` 或 `prism_mw-2.0.0-windows-x86_64.zip`）并解压至任意目录（例如 `/opt/prism_mw`）：

在你的业务工程 `CMakeLists.txt` 中：

```cmake
cmake_minimum_required(VERSION 3.20)
project(my_app LANGUAGES CXX)

find_package(prism_mw 2.0 CONFIG REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE prism_mw::prism_mw)
```

配置并构建业务工程：

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/opt/prism_mw
cmake --build build -j
```

### 方式 2：使用 CMake `FetchContent` 在线集成

当作为子依赖被拉取时，`prism_mw` 会自动关闭测试、示例与安装目标，**零 GoogleTest 依赖**：

```cmake
include(FetchContent)
FetchContent_Declare(
  prism_mw
  GIT_REPOSITORY https://github.com/argusai/prism_mw.git
  GIT_TAG        main # 或指定发版 Tag，如 v2.0.0
)
FetchContent_MakeAvailable(prism_mw)

target_link_libraries(my_app PRIVATE prism_mw::prism_mw)
```

### 方式 3：Git Submodule / `add_subdirectory`

```cmake
add_subdirectory(third_party/prism_mw)
target_link_libraries(my_app PRIVATE prism_mw::prism_mw)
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

只需包含统一聚合头文件 `#include <prism_mw/prism_mw.hpp>`。

### 1. C2 架构风格（异步组件 + 连接器总线 + 监控脚手架）

```cpp
#include <prism_mw/prism_mw.hpp>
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
| `PRISM_MW_BUILD_SHARED` | `OFF` | 构建动态库（`.so` / `.dylib` / `.dll`）；默认构建静态库 |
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
cmake --install build-lib --prefix /tmp/prism_mw_sdk

# 第二步：将 test/ 作为独立项目针对已安装 SDK 构建运行
cmake -S test -B build-test -DCMAKE_PREFIX_PATH=/tmp/prism_mw_sdk
cmake --build build-test -j
ctest --test-dir build-test --output-on-failure

# 第三步：将 example/ 作为独立项目针对已安装 SDK 构建运行
cmake -S example -B build-example -DCMAKE_PREFIX_PATH=/tmp/prism_mw_sdk
cmake --build build-example -j
./build-example/prism_static_demo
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

# 构建预装好 prism_mw SDK 与 CMake/G++ 工具链的开发基础镜像 (prism-mw:sdk)
./script/docker_build.sh --sdk
```

### 2. 原生 Docker / Docker Compose 命令

```bash
# 构建极简运行时镜像并运行不同示例（含跨地址空间 TCP 回环 BorderDemo）
docker build -t prism-mw .
docker run --rm prism-mw prism_static_demo
docker run --rm prism-mw prism_style_demo
docker run --rm prism-mw prism_border_demo

# 使用 Docker Compose 运行指定服务或进入 SDK 交互开发环境
docker compose run --rm border-demo
docker compose run --rm sdk-dev
```

### 3. 基于 `sdk` 镜像构建下游业务应用

```dockerfile
FROM prism-mw:sdk
WORKDIR /app
COPY . .
# 镜像内 /usr/local 已预装 prism_mw，直接 find_package(prism_mw CONFIG REQUIRED) 即可
RUN cmake -S . -B build -G Ninja && cmake --build build
```

---

## GitHub Actions 多平台自动构建与发版

工作流配置文件位于 [.github/workflows/ci-and-release.yml](.github/workflows/ci-and-release.yml)：

1. **日常推送 / PR / 手动触发 (`workflow_dispatch`)**：
   自动在 5 个目标平台矩阵上完成编译、单元测试、SDK 独立消费验证，并在 Actions 页面生成可下载的预编译包 Artifacts：
   - `prism_mw-<ver>-linux-x86_64.tar.gz`
   - `prism_mw-<ver>-linux-arm64.tar.gz`
   - `prism_mw-<ver>-macos-arm64.tar.gz`
   - `prism_mw-<ver>-macos-x86_64.tar.gz`
   - `prism_mw-<ver>-windows-x86_64.zip`
2. **正式发版（推送 `v*` 标签）**：
   ```bash
   git tag v2.0.0
   git push origin v2.0.0
   ```
   推送标签后，GitHub Actions 会自动汇总所有平台安装包并生成 `SHA256SUMS.txt` 校验文件，自动创建包含下载链接与变更日志的 **GitHub Release**。

---

## 核心参考文献

* S. Malek, M. Mikic-Rakic, and N. Medvidovic, *"A Style-Aware Architectural Middleware for Resource-Constrained, Distributed Systems"*, IEEE Transactions on Software Engineering (TSE), Vol. 31, No. 3, March 2005.
* M. Mikic-Rakic and N. Medvidovic, *"Software Architectural Support for Disconnected Operation in Highly Distributed Environments"*, CBSE / WADS 2004.
