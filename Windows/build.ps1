param()
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
try {
    $flags = @('-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-fno-builtin', '-static')
    & gcc @flags -shared library.c -o Windows/first.dll
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & gcc @flags -shared -DSECOND library.c -o Windows/second.dll
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & gcc @flags main.c numbers.c Windows/first.dll -o Windows/linked.exe
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & gcc @flags -DDYNAMIC main.c numbers.c -o Windows/dynamic.exe
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
} finally {
    Pop-Location
}
