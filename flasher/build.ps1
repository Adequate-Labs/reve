# Compiles the sketch and stages the firmware binaries esp-web-tools needs.
param(
  [switch]$CompileOnly,
  [string]$CliPath,
  [string]$LibrariesPath = $env:ARDUINO_LIBRARIES_PATH
)

$ErrorActionPreference = 'Stop'

if (!$CliPath) {
  $bundledCli = "$env:LOCALAPPDATA/Programs/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"
  $CliPath = if (Test-Path $bundledCli) { $bundledCli } else { 'arduino-cli' }
}
if (!$LibrariesPath) {
  $LibrariesPath = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Arduino/libraries'
}

$cli      = $CliPath
$sketch   = Split-Path $PSScriptRoot -Parent
$fqbn     = 'esp32:esp32:esp32s3:PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=huge_app'
$libs     = $LibrariesPath
$buildDir = Join-Path $PSScriptRoot 'build'
$fwDir    = Join-Path $PSScriptRoot 'firmware'
$prefixMaps = foreach ($entry in @(@($sketch, '/src'), @($libs, '/libraries'), @($env:USERPROFILE, '/user'))) {
  if (!$entry[0]) { continue }
  foreach ($prefix in @($entry[0].Replace('\', '/'), $entry[0].Replace('/', '\')) | Select-Object -Unique) {
    '"-ffile-prefix-map=' + $prefix + '=' + $entry[1] + '"'
  }
}
$buildFlags = $prefixMaps -join ' '

# Regenerate the gzipped upload page when its readable source changed.
$pageSrc = Join-Path $sketch 'transfer_page.h'
$pageGz  = Join-Path $sketch 'transfer_page_gz.h'
if (!(Test-Path $pageGz) -or (Get-Item $pageSrc).LastWriteTime -gt (Get-Item $pageGz).LastWriteTime) {
  python (Join-Path $sketch 'tools/page_gz.py') $pageSrc $pageGz
}

& $cli compile --fqbn $fqbn --libraries $libs --build-property "compiler.c.extra_flags=$buildFlags" --build-property "compiler.cpp.extra_flags=$buildFlags" --build-path (Join-Path $buildDir 'cache') --output-dir $buildDir --jobs 0 $sketch
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
if ($CompileOnly) { return }

$bootApp = Get-ChildItem "$env:LOCALAPPDATA/Arduino15/packages/esp32/hardware/esp32/*/tools/partitions/boot_app0.bin" | Select-Object -First 1
if (-not $bootApp) { throw 'boot_app0.bin not found under the esp32 core package' }

New-Item -ItemType Directory -Force $fwDir | Out-Null
Copy-Item "$buildDir/memory-ornament.ino.bootloader.bin"  $fwDir
Copy-Item "$buildDir/memory-ornament.ino.partitions.bin" $fwDir
Copy-Item "$buildDir/memory-ornament.ino.bin"            $fwDir
Copy-Item $bootApp.FullName "$fwDir/boot_app0.bin"

Get-ChildItem $fwDir
