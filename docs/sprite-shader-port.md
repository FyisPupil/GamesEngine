# 精灵着色器移植说明

把分享链接里那套 three.js 风格的精灵着色器（GLSL ES 1.0）接到本引擎的 OpenGL 3.3 core 管线上。

## 新增 / 改动的文件

| 文件 | 作用 |
| --- | --- |
| `src/Render/OpenGL/SpriteShader.h` | 移植后的顶点 / 片元着色器源码（`#version 330 core`） |
| `src/Render/SpriteRenderer.h/.cpp` | 实例化 billboard 绘制、图集 / 调色板 / aux 贴图、uniform 上传 |
| `src/Render/Math.h` | `Vec2/Vec3/Vec4/Mat4`，列主序，`perspective` / `lookAt` / `multiply` |
| `src/Render/Image/WicImage.h/.cpp` | WIC 的 PNG 解码 + 编码（编码给自检截图用） |
| `src/Engine/GraphicEngine.cpp` | `buildShowcaseScene()` 展示场景、`saveFrame()` 离屏截图 |
| `src/platform/init.hpp` | 多了 `visible` 参数，可建隐藏窗口 |
| `main.cpp` | 参数分发（`--selftest` / `--time` / `--ecs`） |
| `Cmakelists.txt` | 加 `/utf-8`（源码是 UTF-8，否则 MSVC 按 936 解析，注释尾字节会吞掉换行导致编译失败） |

## 与原始代码的对应关系

移植只做了机械替换，着色器正文（含全部 37 种 look、`SAFE_LOOKS` 开关）保持原样：

| 原版（three.js / GLSL ES 1.0） | 移植后 |
| --- | --- |
| `attribute` | `in` + `layout(location = N)` |
| `varying` | 顶点 `out` / 片元 `in` |
| `texture2D(...)` | `texture(...)` |
| `gl_FragColor` | 声明的 `out vec4 fragColor` |
| `${Iu}`（JS 模板里烘死的调色板行数） | `uniform float uPalRows` |
| three.js 自动注入的 `position` / `uv` / `viewMatrix` / `projectionMatrix` | 引擎自己声明并上传 |

## 顶点属性契约（location 固定）

| location | 名字 | 类型 | 含义 |
| --- | --- | --- | --- |
| 0 | `position` | vec2 | 单位四边形，`[-0.5, 0.5]`，由着色器乘以 `iSize` |
| 1 | `uv` | vec2 | `[0,1]`，原点在左下 |
| 2 | `iPos` | vec3 | 世界坐标锚点 |
| 3 | `iSize` | vec2 | 世界单位下的宽高 |
| 4 | `iUV` | vec4 | 图集矩形 `(x0, y0, x1, y1)` |
| 5 | `iFx` | vec4 | 见下 |
| 6 | `iTint` | vec4 | `rgb` 状态色，`w` 强度 |
| 7 | `iLook` | vec2 | `x` = look 样式，`y` = 调色板行 |

## uniform 与纹理单元

`viewMatrix`、`projectionMatrix`、`uLean`、`uTexel`、`uTime`、`uFogColor`、`uFogNear`、`uFogFar`、`uLight`、`uPalRows`、`uLookPal`、`uAux`、`map`。

纹理单元：`0` = 图集（`map`），`1` = 调色板（`uLookPal`），`2` = relief 用的法线 / 区域图（`uAux`）。

`uTexel` 是**图集**的 `1/宽, 1/高`（原版是精灵自己那张图，因为这里所有精灵共用一个图集，所以取图集尺寸）。

## `iFx`

| 通道 | 含义 |
| --- | --- |
| `x` | 受击闪白 0..1 |
| `y` | 死亡溶解 0..1（边缘会烧成暖白色） |
| `z` | outline code：`0` 无描边；`1..4` 金/红/白/青；`5+h` 色相偏移；`7` 紫；`8` 绿；`9+h`/`10+h` 变色不带描边；`11+h`/`12+h`/`13+h` 物种色相染色；`20/21/22` 极巨化 / 超极巨化 / mega |
| `w` | 压扁 -1..1（正值变宽变矮） |

## `iTint`

`rgb` 是状态色乘子，`w` 是强度；`w > 1` 走「幽灵紫」分支（`Aspecto Espectral`）；`w < -0.5` 且 `iFx.z > 19.5`（Forma Máxima）时，负值编码的是**闪光色相**（`-(1+hue)` 或 `-(10+tint)`），会在本体上色。

## 调色板纹理

布局是 **4 列 × N 行**：每行是一段 4 阶色带（`p0` 暗部 → `p3` 高光），第 `i` 列即第 `i` 阶。

- 每种 look 通过 `iLook.y` 选自己的行；
- 各 look 内部的 `p0..p3` 用法不同（有的当配色，有的当描边色）；
- `relief`（样式 27）会读 `iLook.y + 0..4` 共 5 行（wire / body / inlay / metal / light），所以行号要留出 4 行余量。

demo 里 `iLook.y = 样式号`，只是为了让 37 种效果各有配色；接你自己的美术资源时，这一行应换成游戏里 `lookPalRow` 的真实值。

## 注意事项

- **图集必须 nearest 采样**：look 库大量按 `floor(uv / uTexel)` 取像素坐标，线性过滤会让图案糊掉。
- **一个纹素要落到至少一个屏幕像素上**：描边只有 1 纹素宽，精灵在屏幕上太小时描边会整条消失（第一次跑就是这样，把图集从 128 纹素/格降到 64 才显出来）。
- 片元输出会超过 1（发光），要留住高光得用浮点 / HDR 帧缓冲，默认 8 位会被截断。
- `vLocal.y` 的底部压暗、`uFogNear/uFogFar` 的雾都还在，但 demo 里雾是关掉的（near/far 设成极大值）。
- `SAFE_LOOKS` 宏仍然有效：定义了它，整个 look 库会被编译成直通（`lookColor` 返回原色），可以用来对比性能或排查。

## 构建与运行

```powershell
cmake -S . -B build2 -G "Visual Studio 18 2026" -A x64 `
  -DCMAKE_TOOLCHAIN_FILE="D:/fangyan/ENV/vcpkg/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build2 --config Debug

build2\Debug\CMakeDemo.exe                          # 窗口展示，Esc 退出
build2\Debug\CMakeDemo.exe --selftest shot.png --time 2.7   # 隐藏窗口渲一帧存盘
build2\Debug\CMakeDemo.exe --ecs                    # 顺带跑一遍 flecs 示例
```

> 仓库里原来的 `build/` 目录是坏的：它的 `CMakeCache.txt` 指向 `D:/project/test`（整个工程被移动过），`cmake --build build` 会直接报源码目录不存在。上面的 `build2/` 是重新配置的可用目录。

## 展示场景

`buildShowcaseScene()` 生成 8 × 7 = 56 个精灵：

- 第 0 行：`iFx.z` 的描边码 0..7；
- 第 1–5 行：`iLook.x` 的样式 1..37，第 5 行末尾是 `20 / 21 / 22` 三种 Forma Máxima；
- 第 6 行：溶解 0.35 / 0.65、受击闪白、状态染色、幽灵紫、压扁正负、带色相染色的彩色描边。
