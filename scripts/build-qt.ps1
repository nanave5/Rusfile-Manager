param([string]$Root = "$env:RUNNER_TEMP\rusfile-qt-6.11.3-no-winsdkicu", [string]$Version = '6.11.3')
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) { throw 'Use an x64 Visual Studio Developer PowerShell (MSVC).' }
$Root = [IO.Path]::GetFullPath($Root)
$prefix = Join-Path $Root 'install'
$src = Join-Path $Root "qtbase-everywhere-src-$Version"
$build = Join-Path $Root 'build'
$archive = Join-Path $Root "qtbase-everywhere-src-$Version.zip"
$marker = Join-Path $prefix 'rusfile-static-no-winsdkicu-ok.txt'
if (Test-Path $marker) { Write-Host "Using cached static Qt: $prefix"; exit 0 }
New-Item -ItemType Directory -Force $Root,$build | Out-Null
$series = ($Version.Split('.')[0..1] -join '.')
if (-not (Test-Path (Join-Path $src 'configure.bat'))) {
    Invoke-WebRequest "https://download.qt.io/archive/qt/$series/$Version/submodules/qtbase-everywhere-src-$Version.zip" -OutFile $archive
    tar -xf $archive -C $Root
    if ($LASTEXITCODE) { throw 'Qt extraction failed' }
}
Push-Location $build
try {
    & "$src\configure.bat" -prefix $prefix -opensource -confirm-license -release -static -static-runtime -no-opengl -no-icu -no-feature-winsdkicu -no-ssl -nomake examples -nomake tests -qt-zlib -qt-libpng -qt-libjpeg -qt-pcre -qt-harfbuzz -qt-freetype -qt-doubleconversion
    if ($LASTEXITCODE) { throw 'Qt configure failed' }
    cmake --build . --parallel 4
    if ($LASTEXITCODE) { throw 'Qt build failed' }
    cmake --install .
    if ($LASTEXITCODE) { throw 'Qt install failed' }
    Set-Content -Path $marker -Value "Qt $Version / x64 / static CRT / raster widgets / no ICU"
} finally { Pop-Location }
