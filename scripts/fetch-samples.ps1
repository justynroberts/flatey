# Downloads the Salamander Grand Piano V3 samples (CC BY 3.0, about 720 MB)
# into samples/SalamanderGrandPiano, where a development build looks for them.
$ErrorActionPreference = 'Stop'

$target = Join-Path (Split-Path -Parent $PSScriptRoot) 'samples\SalamanderGrandPiano'

if (Test-Path (Join-Path $target 'Samples\A0v1.flac')) {
    Write-Host "Samples already present in $target"
    exit 0
}

New-Item -ItemType Directory -Force (Split-Path -Parent $target) | Out-Null
git clone --depth 1 https://github.com/sfzinstruments/SalamanderGrandPiano.git $target
Write-Host "Samples downloaded to $target"
