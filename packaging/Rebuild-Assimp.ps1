$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -version '[17.0,18.0)' -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio 2022 with C++ tools is required.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path -LiteralPath $cmake)) { throw 'Install the C++ CMake tools component in Visual Studio.' }
$work = Join-Path $root 'bld/assimp-source'
New-Item -ItemType Directory -Force $work | Out-Null
$archive = Join-Path $work 'v5.2.5.zip'
if (-not (Test-Path -LiteralPath $archive)) {
    Invoke-WebRequest 'https://codeload.github.com/assimp/assimp/zip/refs/tags/v5.2.5' -OutFile $archive
}
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne '5384877D53BE7B5BBF50C26AB3F054BEC91B3DF8614372DCD7240F44F61C509B') { throw 'Assimp source checksum mismatch.' }
Expand-Archive -LiteralPath $archive -DestinationPath $work -Force
$source = Join-Path $work 'assimp-5.2.5'
$build = Join-Path $work 'build'
$install = Join-Path $root 'external/assimp/5.2.5-release'
& $cmake -S $source -B $build -G 'Visual Studio 17 2022' -A x64 -DASSIMP_BUILD_TESTS=OFF -DASSIMP_BUILD_ASSIMP_TOOLS=OFF -DASSIMP_BUILD_SAMPLES=OFF -DASSIMP_BUILD_ZLIB=ON -DASSIMP_NO_EXPORT=ON -DUSE_STATIC_CRT=ON -DASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT=OFF -DASSIMP_BUILD_FBX_IMPORTER=ON -DASSIMP_BUILD_OBJ_IMPORTER=ON -DASSIMP_BUILD_X_IMPORTER=ON "-DCMAKE_INSTALL_PREFIX=$install"
if ($LASTEXITCODE -ne 0) { throw 'Assimp configuration failed.' }
& $cmake --build $build --config Release --target INSTALL --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Assimp build failed.' }
