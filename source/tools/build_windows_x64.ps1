# SPDX-License-Identifier: AGPL-3.0-only
param([Parameter(Mandatory=$true)][string] $OutputDirectory)
$ErrorActionPreference = "Stop"
if ($env:OS -ne 'Windows_NT' -or [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne 'X64') {
    throw "This build requires native Windows x64."
}
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if (Test-Path -LiteralPath $OutputDirectory) { throw "Use a new build directory." }
$Out = (New-Item -Path $OutputDirectory -ItemType Directory).FullName
Start-Transcript -Path (Join-Path $Out 'build.log')
function Invoke-Checked {
    param([string] $Command, [string[]] $Arguments)
    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Command failed with exit code $LASTEXITCODE." }
}
try {
    Invoke-Checked python @((Join-Path $PSScriptRoot 'verify_sources.py'))
    Invoke-Checked cmake @('-S',$Root,'-B',$Out,'-A','x64','-DMAG_BUILD_PLUGIN=ON','-DBUILD_TESTING=ON')
    Invoke-Checked cmake @('--build',$Out,'--config','Release','--parallel','4')
    Invoke-Checked ctest @('--test-dir',$Out,'-C','Release','--output-on-failure','--no-tests=error')
    $Bundle = Join-Path $Out 'MagneticEcho3_artefacts\Release\VST3\Magnetic Echo 3.vst3'
    $Module = Join-Path $Bundle 'Contents\x86_64-win\Magnetic Echo 3.vst3'
    if (!(Test-Path -LiteralPath (Join-Path $Bundle 'Contents\Resources\moduleinfo.json'))) { throw 'Missing VST3 metadata' }
    $Bytes = [System.IO.File]::ReadAllBytes($Module)
    $PE = [BitConverter]::ToInt32($Bytes,0x3c)
    if ([BitConverter]::ToUInt32($Bytes,$PE) -ne 0x4550 -or [BitConverter]::ToUInt16($Bytes,$PE+4) -ne 0x8664) {
        throw 'Expected an x64 VST3 PE image'
    }
    Get-FileHash -LiteralPath $Module -Algorithm SHA256
} finally { Stop-Transcript }
