# Copies this project onto the travel drive and checks every file arrived intact. Only run it when the owner asks.
# It never deletes anything on the drive and skips the rebuildable or machine-only folders. It refuses to copy if
# the drive has git commits or uncommitted changes that this copy lacks (that work would be overwritten).
#   powershell -File Scripts\copy_to_drive.ps1                  (default destination D:\Unreal\Dev\RidgeDrop)
param([string]$Destination = "D:\Unreal\Dev\RidgeDrop")

$Src = Split-Path $PSScriptRoot -Parent
$Skip = @("Intermediate", "DerivedDataCache", "Saved")
if (-not (Test-Path (Join-Path $Destination "RidgeDrop.uproject"))) { "STOPPED: no Ridge Drop project at $Destination (is the drive plugged in?)"; exit 1 }

# Refuse if the drive has work this copy doesn't.
$git = @("-c", "safe.directory=$($Destination -replace '\\', '/')", "-C", $Destination)
$dstHead = (& git @git rev-parse HEAD).Trim()
& git -C $Src merge-base --is-ancestor $dstHead HEAD
if ($LASTEXITCODE -ne 0) { "STOPPED: the drive has commits this copy doesn't (drive at $dstHead). Merge them first."; exit 1 }
# The .claude folder holds each computer's own Claude settings (not in git), so it does not count.
if (& git @git status --porcelain -- . ":(exclude).claude") { "STOPPED: the drive has uncommitted changes. Commit or move them first."; exit 1 }

# Prove the drive can be written before copying.
$probe = Join-Path $Destination ".copy_probe.tmp"
Set-Content $probe "ok"
if ((Get-Content $probe) -ne "ok") { "STOPPED: could not write to the drive."; exit 1 }
Remove-Item $probe

$log = Join-Path $env:TEMP "ridgedrop_copy.log"
$exclude = $Skip | ForEach-Object { Join-Path $Src $_ }
robocopy $Src $Destination /E /XD @exclude /R:2 /W:2 /NP /NFL /NDL /LOG:"$log" | Out-Null
if ($LASTEXITCODE -ge 8) { "COPY FAILED (robocopy code $LASTEXITCODE, log $log)"; exit 1 }
$copied = (Select-String -Path $log -Pattern "^\s+Files :\s+\d+\s+(\d+)").Matches[0].Groups[1].Value

# Check every file: same size and SHA-256 hash on both sides.
$skipPattern = '^(' + ($Skip -join '|') + ')(\\|$)'
$files = Get-ChildItem $Src -Recurse -File -Force | Where-Object { $_.FullName.Substring($Src.Length + 1) -notmatch $skipPattern }
$bad = @()
foreach ($f in $files) {
    $rel = $f.FullName.Substring($Src.Length + 1)
    $d = Join-Path $Destination $rel
    if (-not (Test-Path -LiteralPath $d)) { $bad += "missing $rel"; continue }
    if ($f.Length -ne (Get-Item -LiteralPath $d -Force).Length -or
        (Get-FileHash -LiteralPath $f.FullName).Hash -ne (Get-FileHash -LiteralPath $d).Hash) { $bad += "different $rel" }
}
if ($bad) { "CHECK FAILED: $($bad.Count) of $($files.Count) files differ: " + (($bad | Select-Object -First 3) -join "; "); exit 1 }
"Copied $copied changed files; all $($files.Count) files match on the drive. Drive is at $((& git @git log --oneline -1).Trim()). Safe to eject."
