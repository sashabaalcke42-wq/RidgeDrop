# Checks a step: build, automation tests, then one editor launch that plays the workshop level (and, with -Shots,
# takes screenshots first). Prints a summary of five lines or fewer; full logs go to Saved\Checks.
#   powershell -File Scripts\check.ps1                                 build + all RidgeDrop tests + Play check
#   powershell -File Scripts\check.ps1 -Tests RidgeDrop.Assembly       only some tests
#   powershell -File Scripts\check.ps1 -Shots                          also screenshots (Saved\Checks\*.png)
#   powershell -File Scripts\check.ps1 -NoPlay                         skip the editor launch
param([string]$Tests = "RidgeDrop", [switch]$Shots, [switch]$NoPlay)

$Root = Split-Path $PSScriptRoot -Parent
$Proj = Join-Path $Root "RidgeDrop.uproject"
$UE = "C:\Program Files\Epic Games\UE_5.8\Engine"
$Out = Join-Path $Root "Saved\Checks"
New-Item -ItemType Directory -Force $Out | Out-Null
$PidFile = Join-Path $Root "Saved\claude_editor_pids.txt"
$Summary = @()

# 1. Build.
$build = & "$UE\Build\BatchFiles\Build.bat" RidgeDropEditor Win64 Development -Project="$Proj" -WaitMutex 2>&1
$build | Out-File (Join-Path $Out "build.log") -Encoding utf8
if ($LASTEXITCODE -ne 0) {
    $why = ($build | Select-String "error|blocked" | Select-Object -First 2 | ForEach-Object { $_.Line.Trim() }) -join " | "
    "BUILD FAILED: $why"
    exit 1
}
$Summary += "Build: OK"

# 2. Tests (headless).
$testLog = Join-Path $Out "tests.log"
& "$UE\Binaries\Win64\UnrealEditor-Cmd.exe" $Proj -ExecCmds="Automation RunTests $Tests; Quit" -unattended -nullrhi -nosplash -abslog="$testLog" | Out-Null
$done = @(Select-String -Path $testLog -Pattern "Test Completed")
$failed = @($done | Where-Object { $_.Line -notmatch "Result=\{Success\}" } | ForEach-Object { if ($_.Line -match "Name=\{([^}]+)\}") { $Matches[1] } })
$Summary += "Tests ($Tests): $($done.Count - $failed.Count)/$($done.Count) passed" + $(if ($failed) { " - FAILED: " + ($failed -join ", ") } else { "" })

# 3. One editor launch: optional screenshots, then Play, switch the shock, Esc, quit.
if (-not $NoPlay) {
    $shotDir = Join-Path $Root "Saved\Screenshots\WindowsEditor"
    New-Item -ItemType Directory -Force $shotDir | Out-Null
    $before = @(Get-ChildItem $shotDir -Filter *.png | ForEach-Object Name)
    $playLog = Join-Path $Out "play.log"
    $py = (Join-Path $PSScriptRoot "play_check.py") -replace '\\', '/'
    $arg = if ($Shots) { " shots" } else { "" }
    $editor = Start-Process "$UE\Binaries\Win64\UnrealEditor.exe" -ArgumentList "`"$Proj`"", "-ExecCmds=`"py $py$arg`"", "-nosplash", "-abslog=`"$playLog`"" -PassThru
    # Remember the editor we started, so close_test_editor.ps1 can close it (and only it) if it ever hangs.
    Add-Content $PidFile $editor.Id
    if (-not $editor.WaitForExit(900000)) { $Summary += "Play: editor still running after 15 min (close it with Scripts\close_test_editor.ps1)" }
    else {
        $lines = @(Get-Content $playLog)
        $a = ($lines | Select-String "CHECK begin play" | Select-Object -First 1).LineNumber
        $b = ($lines | Select-String "CHECK quit" | Select-Object -First 1).LineNumber
        if ($a -and $b) {
            $warn = @($lines[($a - 1)..($b - 1)] | Select-String ": Warning:|: Error:")
            $toggles = @($lines | Select-String "CHECK toggled").Count
            $Summary += "Play then Esc: $($warn.Count) warnings/errors, shock switched $toggles times" + $(if ($warn) { " - first: " + $warn[0].Line.Trim() } else { "" })
        }
        else { $Summary += "Play: did not finish (see Saved\Checks\play.log)" }
        if ($Shots) {
            $names = @(Select-String -Path $playLog -Pattern "CHECK shot (\S+)" | ForEach-Object { $_.Matches[0].Groups[1].Value })
            $new = @(Get-ChildItem $shotDir -Filter *.png | Where-Object { $before -notcontains $_.Name } | Sort-Object Name)
            for ($i = 0; $i -lt [Math]::Min($names.Count, $new.Count); $i++) { Copy-Item $new[$i].FullName (Join-Path $Out "$($names[$i]).png") -Force }
            $Summary += "Screenshots: $([Math]::Min($names.Count, $new.Count)) in Saved\Checks"
        }
    }
    $remaining = @(Get-Content $PidFile -ErrorAction SilentlyContinue | Where-Object { $_ -ne "$($editor.Id)" })
    if ($remaining) { Set-Content $PidFile $remaining } else { Remove-Item $PidFile -ErrorAction SilentlyContinue }
}
$Summary
