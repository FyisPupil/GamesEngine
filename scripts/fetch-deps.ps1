# =============================================================================
# fetch-deps.ps1 —— 补齐 3rd/ 下的本地源码依赖
#
# 用法：pwsh scripts/fetch-deps.ps1
# 说明：只克隆不存在的目录，不会覆盖或删除已有内容。
# =============================================================================

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$thirdParty = Join-Path $repoRoot '3rd'

if (-not (Test-Path $thirdParty)) {
    New-Item -ItemType Directory -Path $thirdParty | Out-Null
}

# 目录名 -> (仓库地址, 标签)
$dependencies = @(
    @{ Path = 'glm';             Url = 'https://github.com/g-truc/glm.git';           Tag = '1.1.0' },
    @{ Path = 'spdlog-1.17.0';   Url = 'https://github.com/gabime/spdlog.git';        Tag = 'v1.17.0' },
    @{ Path = 'googletest';      Url = 'https://github.com/google/googletest.git';    Tag = 'v1.18.0' },
    @{ Path = 'imgui-1.93.1';    Url = 'https://github.com/ocornut/imgui.git';        Tag = 'v1.93.1' }
)

foreach ($dependency in $dependencies) {
    $target = Join-Path $thirdParty $dependency.Path

    if (Test-Path $target) {
        Write-Host "[skip] $($dependency.Path) 已存在" -ForegroundColor DarkGray
        continue
    }

    Write-Host "[clone] $($dependency.Path) <- $($dependency.Url) ($($dependency.Tag))" -ForegroundColor Cyan
    git clone --depth 1 --branch $dependency.Tag $dependency.Url $target
    if ($LASTEXITCODE -ne 0) {
        Write-Host "[warn] $($dependency.Path) 克隆失败（网络或标签不存在），请手动处理" -ForegroundColor Yellow
    }
}

Write-Host ''
Write-Host '本地源码依赖处理完毕。' -ForegroundColor Green
Write-Host '还需要用 vcpkg 安装：glfw3 entt nlohmann-json --triplet x64-windows' -ForegroundColor Green
