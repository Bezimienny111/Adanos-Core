# SPDX-License-Identifier: MPL-2.0
param([Parameter(Mandatory)][string]$Root,[Parameter(Mandatory)][string]$Name)
$ErrorActionPreference='Stop'
if (!$env:VSCMD_VER -or $env:VSCMD_ARG_TGT_ARCH -ne 'x64') {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'MSVC x64 is required' }
    & "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
}
$build=Join-Path $Root 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
Push-Location $build
try {
    $flags = '/nologo','/std:c++20','/O2','/EHsc','/utf-8','/W4','/WX','/DUNICODE','/D_UNICODE','/DNOMINMAX'
    $libs = 'user32.lib','gdi32.lib','gdiplus.lib','ole32.lib','windowscodecs.lib'
    $flags+='/MD',"/I$PSScriptRoot"
    $libs+='crypt32.lib','dwmapi.lib'
    if ($Name -eq 'AdanosCore') {
        & "$Root\Build-Zlib.ps1"
        & "$Root\Build-ReShade.ps1"
        $flags+='/Ireshade-6.9.1\include'
        $libs+='d3d12.lib','d3dcompiler.lib','dxgi.lib'
        $flags+='/Izlib-1.4'
        $libs+='zlib-1.4\inflate.lib'
        & cl @flags /LD ..\Addon.cpp /Fe:AdanosCore.addon64 @libs
        if ($LASTEXITCODE) {throw 'Core build failed'}
        & cl @flags ..\AddonTests.cpp /Fe:AddonTests.exe @libs
        if ($LASTEXITCODE) {throw 'Core tests build failed'}
        & .\AddonTests.exe
        if ($LASTEXITCODE) {throw 'Core tests failed'}
        & cl @flags ..\GpuTests.cpp /Fe:GpuTests.exe @libs
        if ($LASTEXITCODE) {throw 'D3D12 tests build failed'}
        & .\GpuTests.exe
        if ($LASTEXITCODE) {throw 'D3D12 tests failed'}
    } else {
        if ($Name -eq 'ItemMap' -and (Test-Path -LiteralPath "$Root\Build-Detour.ps1")) {
            & "$Root\Build-Detour.ps1"
            $flags+='/DDT_POLYREF64','/Irecastnavigation-1.6.0\Detour\Include'
            $libs+='detour64.lib'
        }
        & cl @flags /DADANOS_PLUGIN /LD ..\Plugin.cpp "/Fe:$Name.dll" @libs
        if ($LASTEXITCODE) {throw "$Name build failed"}
    }
} finally { Pop-Location }
