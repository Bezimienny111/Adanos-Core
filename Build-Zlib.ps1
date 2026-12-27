# SPDX-License-Identifier: MPL-2.0
# Called from the x64 MSVC build directory. Link only the decoder into Core.
$archive='zlib-1.4.tar.gz'
if (!(Test-Path -LiteralPath $archive)) {
    Invoke-WebRequest -UseBasicParsing -Uri "https://zlib.net/$archive" -OutFile $archive
}
if ((Get-FileHash -LiteralPath $archive).Hash -ne '02DD159783677A749C04ADBDD02B55B8A2BCC7E054F51B76B549199A916AD584') {
    throw 'Unexpected zlib 1.4 source archive'
}
if (Test-Path -LiteralPath 'zlib-1.4\inflate.lib') {return}
& tar -xf $archive 'zlib-1.4/*.h' 'zlib-1.4/*.c' zlib-1.4/LICENSE
if ($LASTEXITCODE) {throw 'Cannot unpack zlib'}
Push-Location zlib-1.4
try {
    $units='adler32','crc32','inffast','inflate','inftrees','uncompr','zutil'
    & cl /nologo /O2 /MD /c ($units | ForEach-Object {"$_.c"})
    if ($LASTEXITCODE) {throw 'Cannot compile zlib'}
    & lib /nologo /OUT:inflate.lib ($units | ForEach-Object {"$_.obj"})
    if ($LASTEXITCODE) {throw 'Cannot link zlib'}
} finally {Pop-Location}
