# SPDX-License-Identifier: MPL-2.0
function New-AdanosArchive {
    param([string]$Output,[string]$Name,[hashtable]$Files)
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $folder=[IO.Directory]::CreateDirectory($Output)
    $target=Join-Path $folder.FullName "$Name.zip"
    foreach ($path in $Files.Values) {
        if (![IO.File]::Exists($path)) {throw "Missing $path"}
    }
    $stream=[IO.File]::Open($target,'Create','ReadWrite','None')
    try {
        $zip=[IO.Compression.ZipArchive]::new($stream,'Create')
        try {
            foreach ($key in ($Files.Keys | Sort-Object)) {
                [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$Files[$key],$key) | Out-Null
            }
        } finally { $zip.Dispose() }
    } finally { $stream.Dispose() }
    Write-Output $target
}
