param([Parameter(Mandatory=$true)][string]$Exe)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path $Exe).Path
$deps = & dumpbin /dependents $Exe
if ($LASTEXITCODE) { throw 'dumpbin failed' }
$deps | Write-Host
$bad = $deps | Where-Object { $_ -match '(?i)^\s*(Qt[56].*|qwindows|vcruntime\d+.*|msvcp\d+.*|libgcc.*|libstdc\+\+.*|libwinpthread.*|libssl.*|libcrypto.*|icu.*)\.dll\s*$' }
if ($bad) { throw "Unexpected non-system runtime dependencies: $bad" }
$p = Start-Process -FilePath $Exe -ArgumentList '--smoke-test' -PassThru
if (-not $p.WaitForExit(30000)) { $p.Kill(); throw 'GUI smoke test timed out' }
if ($p.ExitCode -ne 0) { throw "GUI smoke test exit code: $($p.ExitCode)" }
Write-Host 'Dependency and startup checks passed on Windows.'
