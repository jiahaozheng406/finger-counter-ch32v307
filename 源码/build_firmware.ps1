param([string]$Toolchain='')
$Target='FingerCount'
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
if (-not $Toolchain) { $Toolchain=$env:WCH_TOOLCHAIN_BIN }
if (-not $Toolchain) {
    $compiler=Get-Command riscv-wch-elf-gcc.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($compiler) { $Toolchain=Split-Path $compiler.Source -Parent }
}
if (-not $Toolchain) {
    $base=Split-Path (Split-Path $root -Parent) -Parent
    $Toolchain=Join-Path $base 'MounRiver_Studio_Setup_V300_X64\MounRiver_Studio3\resources\app\resources\win32\components\WCH\Toolchain\RISC-V Embedded GCC12\bin'
}
$gcc=Join-Path $Toolchain 'riscv-wch-elf-gcc.exe'
if (-not (Test-Path $gcc)) { throw 'WCH GCC12 not found; pass -Toolchain with its bin directory.' }
$fw=Join-Path $root 'firmware'
$build=Join-Path $fw 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$flags=@('-march=rv32imafc','-mabi=ilp32f','-msmall-data-limit=8','-O2','-g','-ffunction-sections','-fdata-sections','-fno-common','-Wall','-Wextra','-DAB_MCU','-DCH32V30x_D8C','-std=gnu99')
foreach ($inc in @('Physics','BSP','Protocol','User','USB','SDK/Core','SDK/Debug','SDK/Peripheral/inc')) { $flags += '-I'+(Join-Path $fw $inc) }
$sources=@('BSP/bsp.c','User/system_ch32v30x.c','SDK/Core/core_riscv.c','SDK/Startup/startup_ch32v30x_D8C.S','USB/airball_cdc.c','USB/usb_desc.c','USB/ch32v30x_usbfs_device.c')
$flags += '-DAB_FINGER_COUNT'
$sources += @('Gesture/count_oled.c','Gesture/finger_count.c','Display/oled_spi.c','Protocol/protocol.c')
foreach ($name in @('rcc','gpio','usart','tim','misc','dbgmcu','adc')) { $sources += 'SDK/Peripheral/src/ch32v30x_'+$name+'.c' }
$objects=@()
foreach ($source in $sources) {
    $obj=Join-Path $build (($source -replace '[/\\]','_')+'.o')
    & $gcc @flags -c (Join-Path $fw $source) -o $obj
    if ($LASTEXITCODE -ne 0) { throw "Compile failed: $source" }
    $objects += $obj
}
$elf=Join-Path $build ($Target+'.elf')
$linker=Join-Path $fw 'Link.ld'
if ($Target -in @('FingerCount')) {
    # Use the already observed288KiB Flash/32KiB SRAM partition, without option-byte changes.
    $linker=Join-Path $build ($Target+'.ld')
    $layout=(Get-Content -LiteralPath (Join-Path $fw 'Link.ld') -Raw) -replace 'LENGTH = 128K','LENGTH = 288K' -replace 'LENGTH = 24K','LENGTH = 32K'
    # Place heavily reused convolution weights before the large dense table.
    $layout.Replace('*(.rodata)', "*(.gesture_hot)`n        *(.rodata)") | Set-Content -LiteralPath $linker -Encoding ascii
}
& $gcc @flags @objects -T $linker -nostartfiles '--specs=nano.specs' '--specs=nosys.specs' '-Wl,--gc-sections' ('-Wl,-Map='+ (Join-Path $build ($Target+'.map'))) -lm -o $elf
if ($LASTEXITCODE -ne 0) { throw 'Firmware link failed.' }
& (Join-Path $Toolchain 'riscv-wch-elf-objcopy.exe') -O ihex $elf (Join-Path $build ($Target+'.hex'))
if ($LASTEXITCODE -ne 0) { throw 'HEX conversion failed.' }
& (Join-Path $Toolchain 'riscv-wch-elf-objcopy.exe') -O binary $elf (Join-Path $build ($Target+'.bin'))
if ($LASTEXITCODE -ne 0) { throw 'BIN conversion failed.' }
& (Join-Path $Toolchain 'riscv-wch-elf-size.exe') $elf
if ($LASTEXITCODE -ne 0) { throw 'Size report failed.' }
Write-Output 'Firmware build finished. This does not mean it has been flashed.'
