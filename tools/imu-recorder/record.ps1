# Guided IMU recorder for tuning the double-tap detector.
#
# Needs firmware built with USB serial (PENDANT_USB_STDIO=ON, the default).
# Run from PowerShell:
#   powershell -ExecutionPolicy Bypass -File tools\imu-recorder\record.ps1 [-Port COM5]
#
# It walks through a list of motions; for each one press Enter, do the motion
# while the countdown runs, and the pendant's raw 1 kHz accelerometer data,
# plus every knock and face switch the firmware detected, is saved to
# tools\imu-recorder\recordings\<session>\NN-<name>.csv.

param(
    [string]$Port = "COM5",
    [string]$OutDir = (Join-Path $PSScriptRoot "recordings")
)

$steps = @(
    @{ Name = "still";            Secs = 8;  Text = "Hold the pendant STILL in your hand, screen facing you." },
    @{ Name = "screen-double";    Secs = 25; Text = "DOUBLE-tap the SCREEN with a finger, the way you normally switch faces. Do it 6 times, ~3 s apart. Hold it in your hand." },
    @{ Name = "screen-double-soft"; Secs = 25; Text = "DOUBLE-tap the SCREEN 6 times again, but GENTLY - the softest taps you'd expect to work." },
    @{ Name = "screen-double-worn"; Secs = 25; Text = "Hang the pendant on your neck/cord and DOUBLE-tap the SCREEN 6 times, ~3 s apart." },
    @{ Name = "screen-single";    Secs = 20; Text = "SINGLE taps on the SCREEN: 6 taps, ~3 s apart (these should NOT switch)." },
    @{ Name = "back-double";      Secs = 25; Text = "DOUBLE-tap the BACK of the pendant 6 times, ~3 s apart (these should NOT switch)." },
    @{ Name = "shake";            Secs = 12; Text = "SHAKE the pendant hard in different directions (should NOT switch)." },
    @{ Name = "walk";             Secs = 25; Text = "Wear it and WALK around / go up and down a few stairs / jump a little (should NOT switch)." },
    @{ Name = "handling";         Secs = 20; Text = "Normal HANDLING: pick it up, turn it over, put it down, let it swing on the cord (should NOT switch)." }
)

$session = Join-Path $OutDir (Get-Date -Format "yyyyMMdd-HHmmss")
New-Item -ItemType Directory -Force $session | Out-Null

$sp = New-Object System.IO.Ports.SerialPort $Port, 115200
$sp.DtrEnable = $true
$sp.RtsEnable = $true
$sp.ReadTimeout = 50
try {
    $sp.Open()
} catch {
    Write-Host "Can't open $Port : $($_.Exception.Message)" -ForegroundColor Red
    Write-Host "Is the pendant plugged in, and is no other program (serial monitor) using the port?"
    exit 1
}
Start-Sleep -Milliseconds 300
$sp.Write("S")          # make sure a previous recording isn't still running
Start-Sleep -Milliseconds 200
$null = $sp.ReadExisting()

Write-Host ""
Write-Host "Recording to $session" -ForegroundColor Cyan
Write-Host "For each step: read it, get ready, press Enter, then do it while the countdown runs."
Write-Host "Type 's' + Enter to skip a step, 'q' + Enter to quit."

$n = 0
foreach ($step in $steps) {
    $n++
    Write-Host ""
    Write-Host ("[{0}/{1}] {2} ({3} s)" -f $n, $steps.Count, $step.Text, $step.Secs) -ForegroundColor Yellow
    $answer = Read-Host "Enter = start"
    if ($answer -eq 'q') { break }
    if ($answer -eq 's') { continue }

    $buf = New-Object System.Text.StringBuilder
    $null = $sp.ReadExisting()
    $sp.Write("R")
    $start = Get-Date
    $lastShown = -1
    while ($true) {
        $elapsed = ((Get-Date) - $start).TotalSeconds
        if ($elapsed -ge $step.Secs) { break }
        $left = [int][math]::Ceiling($step.Secs - $elapsed)
        if ($left -ne $lastShown) { Write-Host -NoNewline "$left "; $lastShown = $left }
        $null = $buf.Append($sp.ReadExisting())
        Start-Sleep -Milliseconds 20
    }
    $sp.Write("S")
    Start-Sleep -Milliseconds 300
    $null = $buf.Append($sp.ReadExisting())
    Write-Host ""

    $text = $buf.ToString()
    $file = Join-Path $session ("{0:D2}-{1}.csv" -f $n, $step.Name)
    [System.IO.File]::WriteAllText($file, $text)

    $lines = $text -split "`n"
    $samples = ($lines | Where-Object { $_.StartsWith("S,") }).Count
    $knocks = @($lines | Where-Object { $_.StartsWith("K,") })
    $counted = ($knocks | Where-Object { $_.Split(',')[3] -eq '1' }).Count
    $switches = ($lines | Where-Object { $_.StartsWith("W,") }).Count
    $color = if ($samples -lt $step.Secs * 800) { "Red" } else { "Green" }
    Write-Host ("  saved {0}: {1} samples, {2} knocks ({3} counted as screen taps), {4} face switches" -f `
        (Split-Path $file -Leaf), $samples, $knocks.Count, $counted, $switches) -ForegroundColor $color
    if ($samples -lt $step.Secs * 800) {
        Write-Host "  (fewer samples than expected - tell Claude)" -ForegroundColor Red
    }
}

$sp.Write("S")
$sp.Close()
Write-Host ""
Write-Host "Done. Recordings are in $session" -ForegroundColor Cyan
