[CmdletBinding()]
param(
    [ValidateSet('x64')]
    [string] $Target = 'x64',
    [ValidateSet('Debug', 'RelWithDebInfo', 'Release', 'MinSizeRel')]
    [string] $Configuration = 'RelWithDebInfo'
)

$ErrorActionPreference = 'Stop'

if ( $DebugPreference -eq 'Continue' ) {
    $VerbosePreference = 'Continue'
    $InformationPreference = 'Continue'
}

if ( $env:CI -eq $null ) {
    throw "Package-Windows.ps1 requires CI environment"
}

if ( ! ( [System.Environment]::Is64BitOperatingSystem ) ) {
    throw "Packaging script requires a 64-bit system to build and run."
}

if ( $PSVersionTable.PSVersion -lt '7.2.0' ) {
    Write-Warning 'The packaging script requires PowerShell Core 7. Install or upgrade your PowerShell version: https://aka.ms/pscore6'
    exit 2
}

function Package {
    trap {
        Write-Error $_
        exit 2
    }

    $ScriptHome = $PSScriptRoot
    $ProjectRoot = Resolve-Path -Path "$PSScriptRoot/../.."
    $Staging = Join-Path $ProjectRoot "release/$Configuration"
    $Output = Join-Path $ProjectRoot 'release'
    $Packager = Join-Path $ScriptHome 'release_assets.py'

    # The staging tree has been checked by check-staged.ps1. Both archives
    # use exactly those binaries and resources, with different install paths.
    & python $Packager --repo $ProjectRoot package-windows $Staging $Output
    if ($LASTEXITCODE -ne 0) {
        throw "Windows release packaging failed (exit code $LASTEXITCODE)"
    }
}

Package
