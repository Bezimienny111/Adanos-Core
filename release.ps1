param([string]$ReShade,[string]$OutDir="$PSScriptRoot\dist",
      [ValidatePattern('^[0-9]+\.[0-9]+\.[0-9]+$')][string]$Version='0.1.3')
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
    'AdanosCore.addon64'="$PSScriptRoot\build\AdanosCore.addon64"
    'AdanosDocs/Core.md'="$PSScriptRoot\README.md"
    'AdanosTools/index.py'="$PSScriptRoot\index.py"
    'Prepare-Index.cmd'="$PSScriptRoot\Prepare-Index.cmd"
}
New-AdanosArchive $OutDir "Adanos-Core-$Version" $core
if ($ReShade) {
    $core['ReShade/dxgi.dll']=$ReShade
    $core['ReShade/ReShade.ini']="$PSScriptRoot\ReShade.ini"
    $core['ReShade/LICENSE.md']="$PSScriptRoot\ReShade-LICENSE.md"
    New-AdanosArchive $OutDir "Adanos-Core-Full-$Version" $core
}
$sdk=@{}
foreach ($item in (Get-ChildItem -LiteralPath "$PSScriptRoot\sdk" -File)) {
    if ($item.Extension -in '.h','.ps1') { $sdk["sdk/"+$item.Name]=$item.FullName }
}
New-AdanosArchive $OutDir "Adanos-SDK-$Version" $sdk
