param(
    [Parameter(Mandatory)][string]$Server,
    [Parameter(Mandatory)][string]$OutputDir
)
$ErrorActionPreference = 'Stop'
$binary = Get-Item -LiteralPath $Server
if ($binary.Name -ne 'MetasequoiaImeServer.exe' -or $binary.VersionInfo.ProductVersion -notmatch '^\d+\.\d+\.\d+-mixed\.[0-9a-f]+$') {
    throw 'Expected a versioned mixed Server.'
}
$settings = Get-Item -LiteralPath (Join-Path $binary.DirectoryName 'MetasequoiaImeSettings.exe')
if ($settings.VersionInfo.ProductVersion -ne $binary.VersionInfo.ProductVersion) {
    throw 'Server and Settings versions do not match.'
}
$dest = New-Item -ItemType Directory -Path $OutputDir
Copy-Item -LiteralPath $binary.FullName, $settings.FullName -Destination $dest.FullName
Copy-Item -LiteralPath "$PSScriptRoot/Install.cmd", "$PSScriptRoot/../../LICENSE", "$PSScriptRoot/../../THIRD_PARTY_NOTICES.txt", "$PSScriptRoot/../../docs/mixed.md" -Destination $dest.FullName
$hash = (Get-FileHash -LiteralPath $binary.FullName -Algorithm SHA256).Hash
$settingsHash = (Get-FileHash -LiteralPath $settings.FullName -Algorithm SHA256).Hash
$template = Get-Content -LiteralPath "$PSScriptRoot/Install.ps1.in" -Raw
$template.Replace('__SERVER_SHA256__', $hash).Replace('__SETTINGS_SHA256__', $settingsHash) | Set-Content -LiteralPath "$dest/Install.ps1" -Encoding utf8
Write-Output "Server SHA256 $hash"
Write-Output "Settings SHA256 $settingsHash"
