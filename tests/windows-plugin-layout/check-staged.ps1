# Validate the actual staged Windows plugin without loading OBS or NVIDIA drivers.
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $StagingRoot,

    [Parameter(Mandatory)]
    [ValidateSet('legacy', 'modern')]
    [string] $Layout
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Assert-X64PE {
    param([Parameter(Mandatory)][string] $Path)

    $stream = [System.IO.File]::OpenRead((Resolve-Path -LiteralPath $Path).Path)
    try {
        $reader = [System.IO.BinaryReader]::new($stream)
        try {
            if ($stream.Length -lt 64 -or $reader.ReadUInt16() -ne 0x5A4D) {
                throw "Invalid DOS header: $Path"
            }

            $stream.Position = 0x3C
            $peOffset = $reader.ReadInt32()
            if ($peOffset -lt 64 -or $peOffset -gt ($stream.Length - 6)) {
                throw "Invalid PE header offset: $Path"
            }

            $stream.Position = $peOffset
            if ($reader.ReadUInt32() -ne 0x00004550) {
                throw "Invalid PE signature: $Path"
            }
            if ($reader.ReadUInt16() -ne 0x8664) {
                throw "Expected an x64 PE binary: $Path"
            }
        }
        finally {
            $reader.Dispose()
        }
    }
    finally {
        $stream.Dispose()
    }
    Write-Output "PASS: x64 PE binary $Path"
}

$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
$spec = Get-Content -LiteralPath (Join-Path $repo 'buildspec.json') -Raw | ConvertFrom-Json
$root = Join-Path (Resolve-Path -LiteralPath $StagingRoot).Path $spec.name
$legacy = Join-Path $root 'bin/64bit'
if ($Layout -eq 'modern') {
    $binDir = $root
    $otherDir = $legacy
}
else {
    $binDir = $legacy
    $otherDir = $root
}

foreach ($name in @("$($spec.name).dll", "$($spec.name)-test.exe")) {
    $binary = Join-Path $binDir $name
    if (-not (Test-Path -LiteralPath $binary -PathType Leaf)) {
        throw "Missing required binary: $binary"
    }
    if (Test-Path -LiteralPath (Join-Path $otherDir $name)) {
        throw "Mixed legacy and modern installation layouts: $name"
    }
    Assert-X64PE -Path $binary
}

$plugin = Get-Item -LiteralPath (Join-Path $binDir "$($spec.name).dll")
$info = $plugin.VersionInfo
$actualVersion = '{0}.{1}.{2}' -f $info.FileMajorPart, $info.FileMinorPart, $info.FileBuildPart
if ($actualVersion -ne $spec.version) {
    throw "Plugin DLL version $actualVersion does not match buildspec version $($spec.version)"
}
Write-Output "PASS: plugin DLL version $actualVersion matches buildspec"

$sourceLocale = Join-Path $repo 'data/locale'
$stagedLocale = Join-Path $root 'data/locale'
$expected = @(Get-ChildItem -LiteralPath $sourceLocale -File -Filter '*.ini')
$actual = @(Get-ChildItem -LiteralPath $stagedLocale -File -Filter '*.ini')
if ($expected.Count -eq 0 -or $expected.Count -ne $actual.Count) {
    throw "Unexpected localization file count: expected $($expected.Count), got $($actual.Count)"
}
foreach ($file in $expected) {
    $stagedFile = Join-Path $stagedLocale $file.Name
    if (-not (Test-Path -LiteralPath $stagedFile -PathType Leaf)) {
        throw "Missing localization file: $($file.Name)"
    }
    $sourceHash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    $stagedHash = (Get-FileHash -LiteralPath $stagedFile -Algorithm SHA256).Hash
    if ($sourceHash -ne $stagedHash) {
        throw "Localization file differs from source: $($file.Name)"
    }
}
Write-Output "PASS: $($expected.Count) localization files match the source"
Write-Output "PASS: $Layout installation layout, x64 plugin and tester, matching version and resources"
