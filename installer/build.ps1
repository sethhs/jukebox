$here = $PSScriptRoot
$root = Split-Path $here

cmake -S $root -B "$root\build"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build "$root\build" --config Release --target Jukebox_VST3 Jukebox_Standalone
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { Write-Error "Inno Setup 6 not found (winget install JRSoftware.InnoSetup)"; exit 1 }
& $iscc /Q (Join-Path $here "jukebox.iss")
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Get-ChildItem (Join-Path $here "Output") | Select-Object Name, @{ n = "MB"; e = { [math]::Round($_.Length / 1MB, 1) } }
