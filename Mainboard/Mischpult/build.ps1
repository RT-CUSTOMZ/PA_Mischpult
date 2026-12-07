param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Debug"
)

$ErrorActionPreference = "Stop"

$toolchainRoot = if ($env:AVR_TOOLCHAIN_PATH) {
    $env:AVR_TOOLCHAIN_PATH
} else {
    "C:\Program Files (x86)\Atmel\Studio\7.0\toolchain\avr8\avr8-gnu-toolchain"
}
$devicePackRoot = if ($env:AVR_DFP_PATH) {
    $env:AVR_DFP_PATH
} else {
    "C:\Program Files (x86)\Atmel\Studio\7.0\Packs\atmel\XMEGAA_DFP\1.3.146"
}

$binPath = Join-Path $toolchainRoot "bin"
$gcc = Join-Path $binPath "avr-gcc.exe"
$objcopy = Join-Path $binPath "avr-objcopy.exe"
$objdump = Join-Path $binPath "avr-objdump.exe"
$size = Join-Path $binPath "avr-size.exe"
$devicePath = Join-Path $devicePackRoot "gcc\dev\atxmega256a3u"
$includePath = Join-Path $devicePackRoot "include"

foreach ($requiredPath in @($gcc, $objcopy, $objdump, $size, $devicePath, $includePath)) {
    if (-not (Test-Path -LiteralPath $requiredPath)) {
        throw "Required AVR toolchain or device-pack path not found: $requiredPath. Set AVR_TOOLCHAIN_PATH or AVR_DFP_PATH if installed elsewhere."
    }
}

function Invoke-AvrTool {
    param(
        [Parameter(Mandatory = $true)]
        [string]$Executable,
        [Parameter(Mandatory = $true)]
        [string[]]$Arguments
    )

    & $Executable @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "AVR tool failed with exit code $LASTEXITCODE`: $Executable"
    }
}

$projectPath = $PSScriptRoot
$outputPath = Join-Path (Join-Path $projectPath ".vscode-build") $Configuration
New-Item -ItemType Directory -Path $outputPath -Force | Out-Null

$commonFlags = @(
    "-x", "c",
    "-funsigned-char",
    "-funsigned-bitfields",
    "-I", $includePath,
    "-I", $projectPath,
    "-ffunction-sections",
    "-fdata-sections",
    "-fpack-struct",
    "-fshort-enums",
    "-mrelax",
    "-Wall",
    "-mmcu=atxmega256a3u",
    "-B", $devicePath,
    "-std=gnu99"
)

if ($Configuration -eq "Debug") {
    $configurationFlags = @("-DDEBUG", "-DF_CPU=32000000UL", "-O1", "-g2")
} else {
    $configurationFlags = @("-DNDEBUG", "-DF_CPU=32000000UL", "-Os")
}

$sourceFiles = Get-ChildItem -LiteralPath $projectPath -Filter "*.c" -File | Sort-Object Name
if ($sourceFiles.Count -eq 0) {
    throw "No C source files found in $projectPath."
}

$objectFiles = @()
foreach ($sourceFile in $sourceFiles) {
    $objectPath = Join-Path $outputPath ($sourceFile.BaseName + ".o")
    $dependencyPath = Join-Path $outputPath ($sourceFile.BaseName + ".d")
    $objectFiles += $objectPath
    Write-Host "Building $($sourceFile.Name)"
    $compileArguments = $commonFlags + $configurationFlags + @(
        "-MD", "-MP",
        "-MF", $dependencyPath,
        "-c", $sourceFile.FullName,
        "-o", $objectPath
    )
    Invoke-AvrTool -Executable $gcc -Arguments $compileArguments
}

$elfPath = Join-Path $outputPath "Mischpult.elf"
$mapPath = Join-Path $outputPath "Mischpult.map"
$linkArguments = @(
    "-o", $elfPath
) + $objectFiles + @(
    "-Wl,-Map=$mapPath",
    "-Wl,--start-group",
    "-lm",
    "-Wl,--end-group",
    "-Wl,--gc-sections",
    "-mrelax",
    "-mmcu=atxmega256a3u",
    "-B", $devicePath
)
Invoke-AvrTool -Executable $gcc -Arguments $linkArguments

$hexPath = Join-Path $outputPath "Mischpult.hex"
Invoke-AvrTool -Executable $objcopy -Arguments @(
    "-O", "ihex",
    "-R", ".eeprom",
    "-R", ".fuse",
    "-R", ".lock",
    "-R", ".signature",
    "-R", ".user_signatures",
    $elfPath,
    $hexPath
)

$eepromPath = Join-Path $outputPath "Mischpult.eep"
Invoke-AvrTool -Executable $objcopy -Arguments @(
    "-j", ".eeprom",
    "--set-section-flags=.eeprom=alloc,load",
    "--change-section-lma", ".eeprom=0",
    "--no-change-warnings",
    "-O", "ihex",
    $elfPath,
    $eepromPath
)

$listingPath = Join-Path $outputPath "Mischpult.lss"
& $objdump -h -S $elfPath | Set-Content -LiteralPath $listingPath -Encoding Ascii
if ($LASTEXITCODE -ne 0) {
    throw "AVR objdump failed with exit code $LASTEXITCODE`: $objdump"
}

$srecPath = Join-Path $outputPath "Mischpult.srec"
Invoke-AvrTool -Executable $objcopy -Arguments @(
    "-O", "srec",
    "-R", ".eeprom",
    "-R", ".fuse",
    "-R", ".lock",
    "-R", ".signature",
    "-R", ".user_signatures",
    $elfPath,
    $srecPath
)

Invoke-AvrTool -Executable $size -Arguments @($elfPath)
