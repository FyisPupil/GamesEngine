# GamesEngine

基于现代 C++ 的模块化游戏引擎：ECS + RHI（跨图形 API 抽象）+ OpenGL 后端，逐步扩展到 Vulkan。

> 开发阶段：**阶段 07 完成**（PBR 材质 + 多光源 + 方向光阴影 + HDR/ACES 色调映射）

## 当前能力

| 模块 | 状态 | 说明 |
|---|---|---|
| Core | ✅ | Application / Layer / LayerStack / Event / Timer / Log(spdlog) / Assert / FileSystem / LinearAllocator / ThreadPool |
| Platform | ✅ | GLFW 窗口抽象、输入、VSync、OpenGL 4.5 core 上下文、DPI 感知、framebuffer 尺寸查询 |
| Render/Camera | ✅ | PerspectiveCamera、CameraController（WASD + 右键拖动/F1 锁定视角） |
| Render/Geometry | ✅ | 立方体几何生成（CCW 绕序，带单测保证） |
| ECS | ✅ | 基于 EnTT 4.0 的 Registry / System，实体与组件生命周期管理 |
| Scene | ✅ | Transform 层级、Movement/Transform/Camera 系统、SceneManager、JSON 序列化 |
| RHI | ✅ | 设备 / 缓冲 / 着色器 / 管线 / 命令缓冲 / 纹理（含 RGBA16F、可采样深度）/ 采样器 / 帧缓冲 / uniform 数组 / 像素回读 |
| OpenGL Backend | ✅ | 手写 GL loader（74 个函数）+ 全套资源实现 |
| Renderer | ✅ | PBR（GGX/Smith/Schlick）、多光源（≤16）、材质分桶 + **实例化绘制**、方向光阴影（PCF）、HDR + ACES + gamma |
| Resources / Physics / Editor | ⬜ | 阶段 08 起 |

实测数据（Debug，RTX 5080）：1004 个网格 + 5 个光源 + 2048² 阴影贴图，
按「材质 + 网格」分组成 **9 个批次、9 次 DrawCall**（实例化前是 1004 次），
提交耗时 1.55 ms → **0.05 ms**，阴影 Pass 同样 1004 → 9 次，稳定 162 FPS（VSync）。

## 架构约束

```
Sandbox ──► Engine（Core / Platform / ECS / Scene / Camera / RHI 接口）
              │                                    ▲
              └──► Backends/OpenGL ────────────────┘（实现 RHI 接口）
```

- `Engine` 公共头里**不出现 GLuint / GLenum / VkBuffer** 等原生类型
- 组件里的 GPU 句柄一律用 64 位后端无关值
- `System` 只能操作 `Registry` 数据，渲染由 Renderer 读取组件完成
- 图形 API 细节只允许出现在 `Backends/`（引擎通过 `rhi::RHIDevice` 间接使用）
- 后端通过 `rhi::RegisterBackendFactory` 自注册，Engine 不认识具体 API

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

当前 99 个用例（Core / Camera / 几何 / ECS / Scene / 序列化 / 离屏渲染 / Renderer / 光源打包 / 材质键 / 阴影 / 色调映射 / 实例化回退），
Debug 与 Release 均全绿。

其中 `Tests/RHI/OpenGLOffscreenTests.cpp` 是真正的集成测试：创建隐藏窗口拿到
GL 4.5 上下文，把内容渲染到离屏 framebuffer，再用 `ReadPixels` 读回像素断言——
覆盖清屏、管线+顶点缓冲、纹理+采样器+索引绘制、深度遮挡顺序。

## 目录

```
Engine/                 引擎静态库 GamesEngine::Engine
  Include/GamesEngine/  公共头（Core / Platform / ECS / Scene / Render / RHI）
  Source/               实现（Core / Platform / Scene / Render / RHI 工厂）
Backends/OpenGL/        OpenGL 后端静态库 OpenGLBackend（手写 GL loader + RHI 实现）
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
| 05 | RHI 抽象层 + OpenGL 后端三角形 | ✅ |
| 06 | RHI 完整化（纹理/采样器/帧缓冲/Uniform）+ 立方体 | ✅ |
| 07 | Renderer（场景渲染 / PBR / 阴影 / 后处理） | ✅ PBR + 多光源 + 材质分桶 + 方向光阴影 + HDR/ACES |
| 08 | 资源管理 | ⬜ |
| 09 | 物理与动画 | ⬜ |
| 10 | 编辑器（ImGui） | ⬜ |
| 11 | Vulkan Backend | ⬜ |
| 12 | 优化 / 测试 / 发布 | ⬜ |
