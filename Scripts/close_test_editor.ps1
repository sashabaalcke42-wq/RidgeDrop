# Closes Unreal editors that Scripts\check.ps1 started (their process ids are in Saved\claude_editor_pids.txt), and
# nothing else: an id is only closed if it is still an UnrealEditor running our play_check.py. The owner's own
# editors are never touched. Asks the window to close first, and only forces it if it has not closed after 20 s.
$Root = Split-Path $PSScriptRoot -Parent
$PidFile = Join-Path $Root "Saved\claude_editor_pids.txt"
if (-not (Test-Path $PidFile)) { "No test editors recorded."; exit 0 }

foreach ($id in @(Get-Content $PidFile | Where-Object { $_ -match '^\d+$' })) {
    $proc = Get-CimInstance Win32_Process -Filter "ProcessId=$id" -ErrorAction SilentlyContinue
    if (-not $proc) { "Editor $id has already closed."; continue }
    if ($proc.Name -ne "UnrealEditor.exe" -or $proc.CommandLine -notmatch "play_check\.py") {
        "Process $id is not one of our test editors; leaving it alone."
        continue
    }
    $p = Get-Process -Id $id
    [void]$p.CloseMainWindow()
    if (-not $p.WaitForExit(20000)) { Stop-Process -Id $id -Force; "Test editor $id did not close; forced it." }
    else { "Test editor $id closed." }
}
Remove-Item $PidFile
