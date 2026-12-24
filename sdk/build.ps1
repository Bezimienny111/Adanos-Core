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
        & cl @flags /LD ..\Addon.cpp /Fe:AdanosCore.addon64 @libs
        if ($LASTEXITCODE) {throw 'Core build failed'}
        & cl @flags ..\AddonTests.cpp /Fe:AddonTests.exe @libs
        if ($LASTEXITCODE) {throw 'Core tests build failed'}
        & .\AddonTests.exe
        if ($LASTEXITCODE) {throw 'Core tests failed'}
    } else {
        & cl @flags /LD ..\Plugin.cpp "/Fe:$Name.dll" @libs
        if ($LASTEXITCODE) {throw "$Name build failed"}
    }
} finally { Pop-Location }
