# Build bad_apple.wup with libwup (Windows PowerShell).
# Layout: this folder sits next to wup-homebrew/ (../wup-homebrew).
# Requires LLVM (C:\Program Files\LLVM\bin) and
#   python -m pip install meson==1.5.2 ninja pillow
$ErrorActionPreference = 'Stop'

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$llvm = Join-Path ${env:ProgramFiles} 'LLVM\bin'
if (Test-Path $llvm) { $env:PATH = "$llvm;$env:PATH" }
foreach ($scheme in @('nt', 'nt_user', 'posix_user')) {
    $scripts = python -c "import sysconfig; print(sysconfig.get_path('scripts', scheme='$scheme') or '')" 2>$null
    if ($scripts -and (Test-Path $scripts)) { $env:PATH = "$scripts;$env:PATH" }
}
if (-not $env:CC) { $env:CC = 'clang' }

Push-Location $here
try {
    python (Join-Path $here '..\wup-homebrew\libwup\tools\wupbuild.py') .
} finally {
    Pop-Location
}
