param([string]$Python='')
$ErrorActionPreference='Stop'
$sourceRoot=$PSScriptRoot
$projectRoot=Split-Path $sourceRoot -Parent
if (-not $Python) {
    $Python=Join-Path $projectRoot '.venv\Scripts\python.exe'
}
if (-not (Test-Path -LiteralPath $Python)) { throw 'Pass -Python with a Python environment containing requirements.txt dependencies.' }
$buildRoot=Join-Path $sourceRoot '构建'
$distRoot=Join-Path $buildRoot 'dist'
$bundle=Join-Path $distRoot '手指识别'
# PyInstaller may replace its own bundle directory. Verify the exact target first.
$absoluteBundle=[IO.Path]::GetFullPath($bundle)
$allowedRoot=[IO.Path]::GetFullPath($sourceRoot).TrimEnd('\')+'\'
if (-not $absoluteBundle.StartsWith($allowedRoot,[StringComparison]::OrdinalIgnoreCase)) { throw 'Bundle path must remain inside source folder.' }
New-Item -ItemType Directory -Path $buildRoot -Force | Out-Null
& $Python -m PyInstaller --noconfirm --onedir --windowed --name '手指识别' --contents-directory '程序依赖' --distpath $distRoot --workpath (Join-Path $buildRoot 'work') --specpath $buildRoot --exclude-module mediapipe --exclude-module tensorflow --exclude-module torch --exclude-module keras --exclude-module h5py --exclude-module matplotlib --exclude-module scipy --exclude-module pandas --exclude-module pytest (Join-Path $sourceRoot 'scripts\launch.py')
if ($LASTEXITCODE -ne 0) { throw 'Application packaging failed.' }
# Publish only after the old executable exits; otherwise Windows keeps the old version.
$appExe=Join-Path $projectRoot '手指识别.exe'
$running=Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $appExe }
foreach($process in $running) { $process.CloseMainWindow() | Out-Null }
foreach($process in $running) { if (-not $process.WaitForExit(8000)) { throw 'Close the running application before publishing the update.' } }
Copy-Item -LiteralPath (Join-Path $bundle '手指识别.exe') -Destination (Join-Path $projectRoot '手指识别.exe') -Force
Copy-Item -LiteralPath (Join-Path $bundle '程序依赖') -Destination $projectRoot -Recurse -Force
# Conda-based venvs are not auto-detected by PyInstaller; preserve their native dependencies.
$basePrefix=(& $Python -c "import sys; print(sys.base_prefix)").Trim()
foreach ($dll in @('ffi.dll','LIBBZ2.dll','libssl-3-x64.dll')) {
    $native=Join-Path $basePrefix ('Library\bin\'+$dll)
    if (Test-Path -LiteralPath $native) { Copy-Item -LiteralPath $native -Destination (Join-Path $projectRoot '程序依赖') -Force }
}
$sourceHash=(Get-FileHash -LiteralPath (Join-Path $bundle '手指识别.exe') -Algorithm SHA256).Hash
$publishedHash=(Get-FileHash -LiteralPath $appExe -Algorithm SHA256).Hash
if($sourceHash -ne $publishedHash) { throw 'Published executable differs from the new build.' }
New-Item -ItemType Directory -Path (Join-Path $projectRoot '数据') -Force | Out-Null
@{exe=$appExe;sha256=$publishedHash;published_at=(Get-Date).ToString('s')} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $projectRoot '数据\应用版本.json') -Encoding utf8
Write-Output $appExe
