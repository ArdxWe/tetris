$ErrorActionPreference = 'Stop'

function Install-Dependency {
    param(
        [string]$Name,
        [string]$Url,
        [string]$ArchiveName,
        [string]$Sha256,
        [string]$Destination,
        [string]$RequiredFile
    )

    $stamp = Join-Path $deps "$ArchiveName.sha256"
    if ((Test-Path -LiteralPath $RequiredFile -PathType Leaf) -and
        (Test-Path -LiteralPath $stamp -PathType Leaf) -and
        [IO.File]::ReadAllText($stamp).Trim() -eq $Sha256) {
        return
    }
    if (Test-Path -LiteralPath $stamp) {
        Remove-Item -LiteralPath $stamp
    }

    $archive = Join-Path $deps $ArchiveName
    if (!(Test-Path -LiteralPath $archive -PathType Leaf) -or
        (Get-FileHash -LiteralPath $archive).Hash -ne $Sha256) {
        Write-Host "Downloading $Name..."
        & curl.exe --fail --location --silent --show-error --retry 2 --output $archive $Url
        if ($LASTEXITCODE -ne 0) { throw "Download failed for $Name ($LASTEXITCODE)." }
    }
    if ((Get-FileHash -LiteralPath $archive).Hash -ne $Sha256) {
        throw "SHA-256 verification failed for $Name."
    }

    Write-Host "Extracting $Name..."
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    & tar.exe -xf $archive -C $Destination
    if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $RequiredFile -PathType Leaf)) {
        throw "Extraction failed for $Name."
    }
    Set-Content -LiteralPath $stamp -Value $Sha256 -Encoding ASCII
}

$deps = Join-Path $PSScriptRoot 'build/deps'
$output = Join-Path $PSScriptRoot 'build/windows-x64'
$compilerBin = Join-Path $deps 'llvm-mingw-20261117-ucrt-x86_64/bin'
$cmake = Join-Path $deps 'cmake-4.5.0-windows-x86_64/bin/cmake.exe'
$ninjaDir = Join-Path $deps 'ninja'
$ninja = Join-Path $ninjaDir 'ninja.exe'
$sdlConfig = Join-Path $deps 'SDL3-3.4.20/x86_64-w64-mingw32/lib/cmake/SDL3'
New-Item -ItemType Directory -Force -Path $deps | Out-Null

$dependencies = @(
    @{
        Name = 'LLVM-MinGW'
        Url = 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261117/llvm-mingw-20261117-ucrt-x86_64.zip'
        ArchiveName = 'llvm.zip'
        Sha256 = '4D002E330A0F703625AA5CCBC37E96F8F824413E163BFC7336774AABD2C3A412'
        Destination = $deps
        RequiredFile = "$compilerBin/clang++.exe"
    }
    @{
        Name = 'CMake'
        Url = 'https://github.com/Kitware/CMake/releases/download/v4.5.0/cmake-4.5.0-windows-x86_64.zip'
        ArchiveName = 'cmake.zip'
        Sha256 = '301B1728317CCD84E984B02E366A8293735BC5AC618757D3D8F58B578F062411'
        Destination = $deps
        RequiredFile = $cmake
    }
    @{
        Name = 'Ninja'
        Url = 'https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-win.zip'
        ArchiveName = 'ninja.zip'
        Sha256 = 'F550FEC705B6D6FF58F2DB3C374C2277A37691678D6ABA463ADCBB129108467A'
        Destination = $ninjaDir
        RequiredFile = $ninja
    }
    @{
        Name = 'SDL3'
        Url = 'https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-devel-3.4.20-mingw.tar.gz'
        ArchiveName = 'sdl.tar.gz'
        Sha256 = 'D2D3BF3FB97A90B22E908A306D7362631EF1BAB229D988FE6669595DC29CD9ED'
        Destination = $deps
        RequiredFile = "$sdlConfig/SDL3Config.cmake"
    }
)

foreach ($dependency in $dependencies) {
    Install-Dependency @dependency
}

$originalPath = $env:Path
try {
    $env:Path = "$compilerBin;$originalPath"
    & $cmake -S $PSScriptRoot -B $output -G Ninja `
        "-DCMAKE_MAKE_PROGRAM=$ninja" `
        "-DCMAKE_CXX_COMPILER=$compilerBin/clang++.exe" `
        "-DSDL3_DIR=$sdlConfig" `
        -DCMAKE_BUILD_TYPE=Release `
        -DCMAKE_EXE_LINKER_FLAGS=-static
    if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed ($LASTEXITCODE)." }
    & $cmake --build $output
    if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)." }
} finally {
    $env:Path = $originalPath
}

Write-Host "Built: $(Join-Path $output 'Tetris.exe')"
Write-Host "Built: $(Join-Path $output 'blockfall_server.exe')"
