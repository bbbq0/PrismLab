# Package the viewer and the published example files from a Git checkout.
[CmdletBinding()]
param([switch]$SkipBuild)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
if (!$SkipBuild) {
    & .\build.cmd
    if ($LASTEXITCODE) { throw 'Build failed' }
}
$files = @('Play.cmd','PrismLab.exe','README.md','CIE_xyz_1931_2deg.csv','CIE_xyz_1931_2deg.csv_metadata.json')
$examples = @(git ls-files -- examples)
if ($LASTEXITCODE -or !$examples.Count) { throw 'Run package.ps1 in a PrismLab Git checkout.' }
$files += $examples
foreach ($file in $files) {
    if (!(Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file" }
}
if ((Get-FileHash -Algorithm MD5 -LiteralPath 'CIE_xyz_1931_2deg.csv').Hash -ne '17cca777db64b17170f06f67ce9d3ab7') {
    throw 'The CIE table differs from the original data file.'
}
$null = New-Item -ItemType Directory -Force -Path dist
$archive = 'dist/PrismLab-Windows-x64.zip'
& tar.exe -a -cf $archive @files
if ($LASTEXITCODE) { throw 'Packaging failed' }
Get-FileHash -Algorithm SHA256 -LiteralPath $archive
