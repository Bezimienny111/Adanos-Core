param([Parameter(Mandatory)][string]$GameRoot,[switch]$SkipBuild)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$gui=(Resolve-Path -LiteralPath (Join-Path $GameRoot 'Data\gui.pak')).Path
if (!(Test-Path -LiteralPath (Join-Path $GameRoot 'Adanos\VobLocator.dat'))) {throw 'Generate the local index first'}
if (!$SkipBuild) {
    foreach ($n in 'Core','VobLocator','ItemMap','TimeMultiplier','FPS'){ & "$root\Adanos-$n\build.ps1" }
}
$files = foreach ($n in 'VobLocator','ItemMap','TimeMultiplier','FPS') {
    $dll=if($n -eq 'FPS'){'AdanosFPS'}else{$n}
    (Resolve-Path -LiteralPath "$root\Adanos-$n\build\$dll.dll").Path
}
Push-Location "$PSScriptRoot\build"
try {
    & .\AddonTests.exe @files
    if($LASTEXITCODE){throw 'Module combinations failed'}
    if (!(Get-Command cl -ErrorAction SilentlyContinue)) {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        & "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
    }
    & cl /nologo /std:c++20 /O2 /EHsc /utf-8 /W4 /WX /MD /DUNICODE /D_UNICODE /DNOMINMAX /I..\sdk ..\Tests.cpp /Fe:Tests.exe user32.lib gdi32.lib gdiplus.lib ole32.lib windowscodecs.lib crypt32.lib dwmapi.lib
    if ($LASTEXITCODE) {throw 'Integration test build failed'}
    & .\Tests.exe --offline $gui
    if ($LASTEXITCODE) {throw 'Integration tests failed'}
} finally { Pop-Location }
