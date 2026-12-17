$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$bin=$env:ARM_GCC_BIN
$dev=$env:STM32H7_DEVICE
$core=$env:CMSIS_CORE
if (Test-Path ./build.local.ps1) { . ./build.local.ps1 }
if (!$bin) { $bin=Split-Path (Get-Command arm-none-eabi-gcc.exe).Source }
foreach ($file in @("$dev\Include\stm32h750xx.h", "$dev\Source\Templates\gcc\startup_stm32h750xx.S", "$core\core_cm7.h", "$bin\arm-none-eabi-gcc.exe")) {
    if (!(Test-Path -LiteralPath $file)) { throw "Missing $file. See README.md." }
}
& "$bin\arm-none-eabi-gcc.exe" -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -g -Wall -Wextra -Werror -ffunction-sections -fdata-sections "-I$dev\Include" "-I$core" "$dev\Source\Templates\gcc\startup_stm32h750xx.S" main.c audio.c control.c motor.c tof.c -nostdlib "-Tlink.ld" "-Wl,--gc-sections" -lm -lc_nano -lgcc -o car.elf
if ($LASTEXITCODE) {throw 'compile failed'}
& "$bin\arm-none-eabi-size.exe" car.elf
& "$bin\arm-none-eabi-objcopy.exe" -O ihex car.elf car.hex
if ($LASTEXITCODE) {throw 'hex failed'}
