param()
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    $flags = @('-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fno-builtin', '-static')
    & gcc @flags timsort.c -o Windows/timsort.exe
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
} finally {
    Pop-Location
}
