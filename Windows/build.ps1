param()
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    $flags = @('-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fno-builtin', '-static')
    & gcc @flags parent.c -o Windows/parent.exe
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & gcc @flags child.c numbers.c -municode -o Windows/child.exe
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
} finally {
    Pop-Location
}
