# 第三方依赖

本仓库**不提交 `3rd/` 目录**（glm 含内嵌测试数据约 95 MB，googletest 约 19 MB），
克隆后需要先补齐依赖。`scripts/fetch-deps.ps1` 会自动克隆下表里"本地源码"的库。

## 一、本地源码依赖（需放在 3rd/ 下）

| 目录 | 版本 | 用途 | 上游 |
|---|---|---|---|
| `3rd/glm` | 1.1.0 | 数学库（向量/矩阵） | https://github.com/g-truc/glm |
| `3rd/spdlog-1.17.0` | 1.17.0 | 日志（自带 bundled fmt） | https://github.com/gabime/spdlog |
| `3rd/googletest` | 1.18.0 | 单元测试 | https://github.com/google/googletest |
| `3rd/imgui-1.93.1` | 1.93.1 | 编辑器 GUI（阶段 10） | https://github.com/ocornut/imgui |

对应的 CMake 封装都在 `cmake/` 下：

| 脚本 | 产出目标 | 说明 |
|---|---|---|
| `cmake/glm.cmake` | `glm::glm` | header-only |
| `cmake/spdlog.cmake` | `spdlog::spdlog` | 关掉 example/test/bench/install |
| `cmake/googletest.cmake` | `GTest::gtest` | 只编译 gtest，不编 gmock |
| `cmake/imgui.cmake` | `imgui::imgui` | core + glfw + opengl3 后端 |

> imgui 目前只被旧的 `CMakeDemo` 目标使用；1.93.1 主干**不含 docking**，
> 阶段 10 要做可停靠面板时需要换成 docking 分支。

## 二、vcpkg 依赖（classic 模式）

需要先安装 vcpkg 并设置 `VCPKG_ROOT`，然后：

```powershell
cd $env:VCPKG_ROOT
.\vcpkg.exe install glfw3 entt nlohmann-json --triplet x64-windows
```

| 包 | 用途 | CMake 目标 |
|---|---|---|
| `glfw3` | 窗口与输入 | `glfw` |
| `entt` | ECS（4.0，要求 C++20） | `EnTT::EnTT` |
| `nlohmann-json` | 场景序列化 | `nlohmann_json::nlohmann_json` |

旧 `CMakeDemo` 目标额外需要 `flecs`、`vulkan`；不需要时用
`-DGRE_BUILD_LEGACY_DEMO=OFF` 关掉它。

## 三、其他

- **Vulkan SDK**：`C:/VulkanSDK/1.4.363.1`（提供 `glslc`，旧 Demo 编译 `.spv` 用）。
  路径在 `CMakeLists.txt` 里通过 `VULKAN_SDK` 缓存变量配置，可按本机修改。
- **OpenGL 函数加载**：手写加载器 `Engine/Source/Platform/GL/GLLoader.*`，**不需要 GLAD/GLEW**。
- **CMake**：3.25+（本机 4.4.0），MSVC 2022+，C++20。

## 四、一键拉取

```powershell
pwsh scripts/fetch-deps.ps1
```

脚本会检查 `3rd/<name>`，不存在才克隆，不会覆盖已有目录。
