# SPDX-License-Identifier: MPL-2.0
param([string]$ReShade,[string]$OutDir="$PSScriptRoot\dist",
      [ValidatePattern('^[0-9]+\.[0-9]+\.[0-9]+$')][string]$Version='0.1.24')
$ErrorActionPreference='Stop'
if ($ReShade) {
    $ReShade=(Resolve-Path -LiteralPath $ReShade).Path
    if ((Get-FileHash -LiteralPath $ReShade).Hash -ne 'DF86E94E6ED75C8CC19866A33064CA6467E6122F8BCDB595F8D234241540852B') {
        throw 'Expected ReShade 6.9.1 x64 with full add-on support'
    }
}
& "$PSScriptRoot\build.ps1"
. "$PSScriptRoot\sdk\Pack.ps1"
$core=@{
    'AdanosDocs/Core-LICENSE.txt'="$PSScriptRoot\LICENSE"
    'AdanosCore.ini.example'="$PSScriptRoot\AdanosCore.ini.example"
    'AdanosCore.addon64'="$PSScriptRoot\build\AdanosCore.addon64"
    'AdanosDocs/Core.md'="$PSScriptRoot\README.md"
    'AdanosDocs/ReShade-LICENSE.md'="$PSScriptRoot\third_party\ReShade-LICENSE.md"
    'AdanosDocs/zlib-LICENSE.txt'="$PSScriptRoot\build\zlib-1.4\LICENSE"
}
New-AdanosArchive $OutDir "Adanos-Core-$Version" $core
if ($ReShade) {
    $core['ReShade/dxgi.dll']=$ReShade
    $core['ReShade/ReShade.ini']="$PSScriptRoot\ReShade.ini"
    $core['ReShade/LICENSE.md']="$PSScriptRoot\third_party\ReShade-LICENSE.md"
    New-AdanosArchive $OutDir "Adanos-Core-Full-$Version" $core
}
$sdk=@{'sdk/LICENSE'="$PSScriptRoot\LICENSE"}
foreach ($item in (Get-ChildItem -LiteralPath "$PSScriptRoot\sdk" -File)) {
    if ($item.Extension -in '.h','.ps1') { $sdk["sdk/"+$item.Name]=$item.FullName }
}
New-AdanosArchive $OutDir "Adanos-SDK-$Version" $sdk
