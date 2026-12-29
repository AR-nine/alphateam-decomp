param(
    [string]$SdkRoot = "$PSScriptRoot\..\build\sdk",
    [string]$GameData = ""
)
$ErrorActionPreference = 'Stop'
$originalPath = $env:Path
$SdkRoot = (Resolve-Path -LiteralPath $SdkRoot).Path
if ($GameData) { $GameData = (Resolve-Path -LiteralPath $GameData).Path }
Push-Location "$PSScriptRoot\.."
try {
    $bin = "$SdkRoot\w64devkit\bin"
    $sdl = "$SdkRoot\SDL2-2.32.10\x86_64-w64-mingw32"
    $mix = "$SdkRoot\SDL2_mixer-2.8.2\x86_64-w64-mingw32"
    foreach ($path in @("$bin\cmake.exe", "$bin\ninja.exe", "$bin\g++.exe", "$sdl\bin\SDL2.dll", "$mix\bin\SDL2_mixer.dll")) {
        if (!(Test-Path -LiteralPath $path)) { throw "Missing $path. See README.md." }
    }
    $env:Path = "$bin;$env:Path"
    $out = 'build/windows'
    & "$bin\cmake.exe" -S . -B $out -G Ninja -DDESKTOP=ON -DBUILD_TESTING=ON '-DCMAKE_BUILD_TYPE=Release' "-DCMAKE_PREFIX_PATH=$sdl;$mix" "-DGAME_DATA:PATH=$GameData"
    if ($LASTEXITCODE) { throw 'CMake configuration failed' }
    & "$bin\cmake.exe" --build $out
    if ($LASTEXITCODE) { throw 'Build failed' }
    Copy-Item "$sdl\bin\SDL2.dll","$mix\bin\SDL2_mixer.dll" $out
    & "$bin\ctest.exe" --test-dir $out --output-on-failure
    if ($LASTEXITCODE) { throw 'Tests failed' }
} finally {
    $env:Path = $originalPath
    Pop-Location
}
