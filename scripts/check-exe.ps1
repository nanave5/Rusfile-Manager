param([Parameter(Mandatory=$true)][string]$Exe)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path $Exe).Path
$deps = & dumpbin /dependents $Exe
if ($LASTEXITCODE) { throw 'dumpbin failed' }
$deps | Write-Host
$bad = $deps | Where-Object { $_ -match '(?i)^\s*(Qt[56].*|qwindows|vcruntime\d+.*|msvcp\d+.*|libgcc.*|libstdc\+\+.*|libwinpthread.*|libssl.*|libcrypto.*|icu.*)\.dll\s*$' }
if ($bad) { throw "Unexpected non-system runtime dependencies: $bad" }
$model = Start-Process -FilePath $Exe -ArgumentList '--model-test' -PassThru
if (-not $model.WaitForExit(30000)) { $model.Kill(); throw 'Compact model test timed out' }
if ($model.ExitCode -ne 0) { throw "Compact model test failed: $($model.ExitCode)" }
Write-Host 'Compact model, tab controls and XInput state tests passed (10003 entries, filter, sort, selection and view switching).'
$p = Start-Process -FilePath $Exe -ArgumentList '--smoke-test' -PassThru
if (-not $p.WaitForExit(30000)) { $p.Kill(); throw 'GUI smoke test timed out' }
if ($p.ExitCode -ne 0) { throw "GUI smoke test exit code: $($p.ExitCode)" }
Write-Host 'Dependency and startup checks passed on Windows.'
