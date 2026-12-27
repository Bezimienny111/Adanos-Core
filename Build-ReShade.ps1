# SPDX-License-Identifier: MPL-2.0
$archive='reshade-6.9.1.zip'
if (!(Test-Path -LiteralPath $archive)) {
    Invoke-WebRequest -UseBasicParsing -Uri 'https://codeload.github.com/crosire/reshade/zip/refs/tags/v6.9.1' -OutFile $archive
}
if ((Get-FileHash -LiteralPath $archive).Hash -ne 'F10A71966F6F0AA2D1E77C2DEB575FDC43514A3E83BD238265353A907853B5FB') {
    throw 'Unexpected ReShade 6.9.1 SDK archive'
}
if (!(Test-Path -LiteralPath 'reshade-6.9.1\include\reshade_events.hpp')) {
    & tar -xf $archive reshade-6.9.1/include
    if ($LASTEXITCODE) {throw 'Cannot unpack ReShade SDK'}
}
