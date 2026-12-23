$ErrorActionPreference = "Stop"
Push-Location -LiteralPath $PSScriptRoot
try {
    if (!(Test-Path -LiteralPath ".sdk/tiny3d-main/build/libt3d.a") -or
        !(Test-Path -LiteralPath ".sdk/cross/opt/libdragon/bin/n64tool")) {
        wsl.exe --exec bash tools/bootstrap.sh
        if ($LASTEXITCODE) { throw "N64 toolchain setup failed." }
    }
    wsl.exe --exec make -j6 check
    if ($LASTEXITCODE) { throw "IslandWalker 64 build or tests failed." }
} finally {
    Pop-Location
}
