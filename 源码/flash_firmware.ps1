param([string]$OpenOcd='', [string]$Image='')
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
if (-not $OpenOcd) { $OpenOcd=$env:WCH_OPENOCD_EXE }
if (-not $OpenOcd) {
    $base=Split-Path $root -Parent
    $OpenOcd=Join-Path $base 'MounRiver_Studio_Setup_V300_X64\MounRiver_Studio3\resources\app\resources\win32\components\WCH\OpenOCD\OpenOCD\bin\openocd.exe'
}
if (-not $Image) { $Image=Join-Path $PSScriptRoot 'firmware\build\FingerCount.elf' }
if (-not (Test-Path $Image)) { throw 'Firmware image missing. Build it first.' }
if (-not (Test-Path $OpenOcd)) { throw 'OpenOCD missing. Pass -OpenOcd with the full path.' }
$cfg=Join-Path (Split-Path $OpenOcd -Parent) 'wch-riscv.cfg'
if (-not (Test-Path -LiteralPath $cfg -PathType Leaf)) { throw 'WCH configuration missing: use the WCH OpenOCD executable with wch-riscv.cfg next to it.' }
$backupDir=Join-Path $root '数据\固件备份'
New-Item -ItemType Directory -Force -Path $backupDir | Out-Null
$tag=Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$backup=(Join-Path $backupDir ('before-'+$tag+'.bin')) -replace '\\','/'
$backupLog=Join-Path $root ('数据\backup-'+$tag+'.log')
$savedPreference=$ErrorActionPreference
$ErrorActionPreference='Continue' # Windows PowerShell 5 represents native stderr log lines as ErrorRecord.
& $OpenOcd -c 'gdb_port disabled' -c 'tcl_port disabled' -c 'telnet_port disabled' -f $cfg -c "init; halt; dump_image {$backup} 0 0x48000; resume; shutdown" 2>&1 | Tee-Object -FilePath $backupLog
$backupCode=$LASTEXITCODE
$ErrorActionPreference=$savedPreference
if ($backupCode -ne 0 -or -not (Test-Path $backup) -or (Get-Item -LiteralPath $backup).Length -ne 294912) { throw 'Full 288 KiB backup failed. No programming was attempted.' }
$log=Join-Path $root ('数据\flash-'+$tag+'.log')
$imagePath=(Resolve-Path -LiteralPath $Image).Path -replace '\\','/'
$ErrorActionPreference='Continue'
& $OpenOcd -c 'gdb_port disabled' -c 'tcl_port disabled' -c 'telnet_port disabled' -f $cfg -c "program {$imagePath} verify reset exit" 2>&1 | Tee-Object -FilePath $log
$code=$LASTEXITCODE
$ErrorActionPreference=$savedPreference
if ($code -ne 0) { throw "OpenOCD programming/verification failed ($code). See $log" }
Write-Output "Programming tool returned success. Confirm the selected firmware's runtime response before claiming board operation. Backup: $backup"
