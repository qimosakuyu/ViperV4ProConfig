[CmdletBinding()]
param([string]$Compiler = 'gcc')

$ErrorActionPreference = 'Stop'

function Assert-PeAmd64([string]$Path) {
    $bytes = [IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 0x44 -or $bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) {
        throw "Not a valid PE file: $Path"
    }
    $peOff = [BitConverter]::ToInt32($bytes, 0x3C)
    if ($peOff -lt 0 -or ($peOff + 6) -gt $bytes.Length -or
        $bytes[$peOff] -ne 0x50 -or $bytes[$peOff + 1] -ne 0x45 -or
        $bytes[$peOff + 2] -ne 0x00 -or $bytes[$peOff + 3] -ne 0x00) {
        throw "Invalid PE header signature/offset: $Path"
    }
    $machine = [BitConverter]::ToUInt16($bytes, $peOff + 4)
    if ($machine -ne 0x8664) {
        throw "Expected AMD64 PE (0x8664), got 0x$($machine.ToString('X4')): $Path"
    }
}

$cc = $null
if (-not $PSBoundParameters.ContainsKey('Compiler') -and $env:RAZERCONFIG_GCC) {
    if (Test-Path -LiteralPath $env:RAZERCONFIG_GCC -PathType Leaf) {
        $cc = (Resolve-Path -LiteralPath $env:RAZERCONFIG_GCC).Path
    } else {
        throw "RAZERCONFIG_GCC not found: $($env:RAZERCONFIG_GCC)"
    }
} elseif (Test-Path -LiteralPath $Compiler -PathType Leaf) {
    $cc = (Resolve-Path -LiteralPath $Compiler).Path
} else {
    $app = Get-Command -Name $Compiler -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($app) {
        $cc = $app.Source
    } elseif ($Compiler -eq 'gcc') {
        $tccApp = Get-Command -Name 'tcc' -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($tccApp) {
            $cc = $tccApp.Source
        }
    }
}
if (-not $cc) { throw "Compiler not found: $Compiler. Add x64 gcc.exe/tcc.exe to PATH or pass -Compiler." }

$name = [IO.Path]::GetFileNameWithoutExtension($cc)
if ($name -eq 'tcc') {
    $warn = @('-Wall')
    $gui = @('-Wl,-subsystem=gui')
} elseif ($name -match '(^|-)gcc(-[0-9.]+)?$') {
    $warn = @('-Wall', '-Wextra', '-Werror')
    $gui = @('-mwindows', '-Os', '-s', '-Wl,--no-insert-timestamp')
} else {
    throw "Unsupported compiler: $name. Use MinGW gcc or x64 tcc."
}

Push-Location -LiteralPath $PSScriptRoot
$runId = [Guid]::NewGuid().ToString('N')
$testSettingsExe = Join-Path ([IO.Path]::GetTempPath()) "razer-check-settings-$runId.exe"
$testTransportExe = Join-Path ([IO.Path]::GetTempPath()) "razer-check-transport-$runId.exe"
$testPollingExe = Join-Path ([IO.Path]::GetTempPath()) "razer-check-polling-$runId.exe"
$testMatrixExe = Join-Path ([IO.Path]::GetTempPath()) "razer-check-matrix-$runId.exe"
$candidate = Join-Path $PSScriptRoot "ViperV4ProConfig-$runId.exe"
try {
    & $cc @warn -DRAZER_NO_SLEEP check-settings.c settings.c devices.c -o $testSettingsExe
    if ($LASTEXITCODE -ne 0) { throw "Test build failed ($LASTEXITCODE)." }
    Assert-PeAmd64 $testSettingsExe
    & $testSettingsExe
    if ($LASTEXITCODE -ne 0) { throw "Settings tests failed ($LASTEXITCODE)." }

    & $cc @warn check-transport.c devices.c -luser32 -o $testTransportExe
    if ($LASTEXITCODE -ne 0) { throw "Transport test build failed ($LASTEXITCODE)." }
    Assert-PeAmd64 $testTransportExe
    & $testTransportExe
    if ($LASTEXITCODE -ne 0) { throw "Transport tests failed ($LASTEXITCODE)." }

    & $cc @warn check-polling.c settings.c devices.c -luser32 -o $testPollingExe
    if ($LASTEXITCODE -ne 0) { throw "Polling test build failed ($LASTEXITCODE)." }
    Assert-PeAmd64 $testPollingExe
    & $testPollingExe
    if ($LASTEXITCODE -ne 0) { throw "Polling tests failed ($LASTEXITCODE)." }

    & $cc @warn check-pid-matrix.c settings.c devices.c -luser32 -o $testMatrixExe
    if ($LASTEXITCODE -ne 0) { throw "PID matrix build failed ($LASTEXITCODE)." }
    Assert-PeAmd64 $testMatrixExe
    & $testMatrixExe
    if ($LASTEXITCODE -ne 0) { throw "PID matrix failed ($LASTEXITCODE)." }

    & $cc @warn @gui main.c settings.c transport.c devices.c -luser32 -lgdi32 -o $candidate
    if ($LASTEXITCODE -ne 0) { throw "Application build failed ($LASTEXITCODE)." }
    Assert-PeAmd64 $candidate
    foreach ($language in '--en', '--zh') {
        $test = Start-Process -FilePath $candidate -ArgumentList '--selftest', $language -PassThru -WindowStyle Hidden
        if (-not $test.WaitForExit(30000)) {
            $test.Kill()
            throw "UI selftest timed out ($language)."
        }
        if ($test.ExitCode -ne 0) { throw "UI selftest failed ($language, exit $($test.ExitCode))." }
        Write-Output "PASS --selftest $language (offline)"
    }
    $exePath = Join-Path $PSScriptRoot 'ViperV4ProConfig.exe'
    $running = Get-Process -Name 'ViperV4ProConfig' -ErrorAction SilentlyContinue
    if ($running) {
        throw "ViperV4ProConfig.exe is currently running (PID $($running.Id -join ', ')). Close it before replacing the executable."
    }
    Move-Item -LiteralPath $candidate -Destination $exePath -Force
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        $h = [BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes($exePath))).Replace('-', '')
    } finally {
        $sha.Dispose()
    }
    Write-Output "BUILT AMD64 ViperV4ProConfig.exe SHA256=$h ($((Get-Item -LiteralPath $exePath).Length) B)"
} finally {
    foreach ($file in $testSettingsExe, $testTransportExe, $testPollingExe, $testMatrixExe, $candidate) {
        if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file -Force -ErrorAction SilentlyContinue }
    }
    Pop-Location
}
