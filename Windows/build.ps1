param()
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    $flags = @('-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fno-builtin', '-static')
    & gcc @flags server.c -o Windows/server.exe
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & gcc @flags client.c -o Windows/client.exe
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
} finally {
    Pop-Location
}
