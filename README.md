# GamesEngine

基于现代 C++ 的模块化游戏引擎：ECS + RHI（跨图形 API 抽象）+ OpenGL 后端，逐步扩展到 Vulkan。

> 开发阶段：**阶段 04 完成**（Core / Platform / ECS / Scene / 序列化）

## 当前能力

| 模块 | 状态 | 说明 |
|---|---|---|
| Core | ✅ | Application / Layer / LayerStack / Event / Timer / Log(spdlog) / Assert / FileSystem / LinearAllocator / ThreadPool |
| Platform | ✅ | GLFW 窗口抽象、输入、VSync、OpenGL 4.5 core 上下文、手写 GL 函数加载器（52 个函数） |
| Render/Camera | ✅ | PerspectiveCamera、CameraController（WASD + 鼠标视角） |
| ECS | ✅ | 基于 EnTT 4.0 的 Registry / System，实体与组件生命周期管理 |
| Scene | ✅ | Transform 层级、Movement/Transform/Camera 系统、SceneManager、JSON 序列化 |
| Renderer | ⬜ | 阶段 07 |
| RHI | ⬜ | 阶段 05（下一步） |
| OpenGL Backend | ⬜ | 阶段 06 |
| Resources / Physics / Editor | ⬜ | 阶段 08 起 |

实测数据（Debug，RTX 5080）：1000 实体创建 2.72 ms，场景更新 0.78 ms/帧，
场景序列化往返 1006 实体（保存 79 ms / 加载 170 ms）。

## 架构约束

```
Sandbox ──► Engine（Core / Platform / ECS / Scene / Camera）
                 │
                 └──► 不依赖任何图形 API
```

- `Engine` 公共头里**不出现 GLuint / GLenum / VkBuffer** 等原生类型
- 组件里的 GPU 句柄一律用 64 位后端无关值
- `System` 只能操作 `Registry` 数据，渲染由 Renderer 读取组件完成
- 图形 API 细节只允许出现在 `Engine/Source/Platform`（及阶段 06 的 `Backends/OpenGL`）

## 构建

前置：Visual Studio 2022+（MSVC）、CMake 3.25+、vcpkg（classic 模式）。

```powershell
# 1. 拉取本地源码依赖（glm / spdlog / googletest / imgui）
pwsh scripts/fetch-deps.ps1

# 2. 用 vcpkg 安装其余依赖
cd $env:VCPKG_ROOT
.\vcpkg.exe install glfw3 entt nlohmann-json --triplet x64-windows

# 3. 配置与构建
cmake --preset windows-x64
cmake --build --preset debug

# 4. 运行
build\Sandbox\Debug\Sandbox.exe
```

体积小的瘦构建（不编译旧的 CMakeDemo）：

```powershell
cmake --preset engine-only
cmake --build --preset engine-only-debug
```

## 测试

```powershell
ctest --test-dir build -C Debug --output-on-failure
```

当前 59 个用例（Core / Camera / ECS / Scene / 序列化），Debug 与 Release 均全绿。

## 目录

```
Engine/                 引擎静态库 GamesEngine::Engine
  Include/GamesEngine/  公共头（Core / Platform / ECS / Scene / Render）
  Source/               实现（Core / Platform / Scene / Render）
Sandbox/                示例程序
Tests/                  单元测试（googletest）
cmake/                  第三方库的 CMake 封装（glm/spdlog/googletest/imgui）
docs/dependencies.md    依赖版本与获取方式
scripts/fetch-deps.ps1  一键拉取本地源码依赖
shaders/                着色器源文件（旧 Demo 用）
```

旧的学习代码（`main.cpp`、`Vulkan_main.cpp`、`src/`、`includes/`）保留在根目录，
由 `GRE_BUILD_LEGACY_DEMO` 控制是否参与构建（默认 ON），迁移完成后删除。

## 依赖

见 [docs/dependencies.md](docs/dependencies.md)。仓库不提交 `3rd/`（体积过大），
克隆后请先执行 `scripts/fetch-deps.ps1`。

## 路线图

| 阶段 | 内容 | 状态 |
|---|---|---|
| 01 | 工程架构（Engine 静态库 + Sandbox） | ✅ |
| 02 | Core 模块 + 单元测试 | ✅ |
| 03 | Platform 层 + 手写 GL loader + 摄像机 | ✅ |
| 04 | ECS + Scene + 序列化 | ✅ |
| 05 | RHI 抽象层 | ⬜ 下一步 |
| 06 | OpenGL Backend | ⬜ |
| 07 | Renderer（PBR / 阴影 / 后处理） | ⬜ |
| 08 | 资源管理 | ⬜ |
| 09 | 物理与动画 | ⬜ |
| 10 | 编辑器（ImGui） | ⬜ |
| 11 | Vulkan Backend | ⬜ |
| 12 | 优化 / 测试 / 发布 | ⬜ |
