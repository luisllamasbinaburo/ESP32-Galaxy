$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$build = Join-Path $PSScriptRoot 'build'
$output = Join-Path $root 'docs/images'
cmake -S $PSScriptRoot -B $build
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
cmake --build $build --config Release
if ($LASTEXITCODE -ne 0) { throw 'Simulator build failed' }
ctest --test-dir $build -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Simulator checks failed' }
$executable = Join-Path $build 'Release/galaxy_sim.exe'
if (-not (Test-Path -LiteralPath $executable)) { $executable = Join-Path $build 'galaxy_sim.exe' }
& $executable $output
if ($LASTEXITCODE -ne 0) { throw 'Image generation failed' }
if (Get-Command magick -ErrorAction SilentlyContinue) {
    $gif = Join-Path $output 'demo.gif'
    magick $gif -layers Optimize $gif
    if ($LASTEXITCODE -ne 0) { throw 'GIF optimization failed' }
    Get-ChildItem -LiteralPath $output -Filter '*.png' | ForEach-Object {
        magick $_.FullName -define png:compression-level=9 $_.FullName
        if ($LASTEXITCODE -ne 0) { throw 'PNG optimization failed' }
    }
}
Get-ChildItem -LiteralPath $output
