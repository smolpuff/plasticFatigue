$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$vc='C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207'
$sdk='C:\Program Files (x86)\Windows Kits\10'
New-Item -ItemType Directory -Force Evidence/Tests | Out-Null
& "$vc\bin\Hostx64\x64\cl.exe" /nologo /W4 /WX /EHsc /std:c++20 /fp:strict /MT "/I$vc\include" "/I$sdk\Include\10.0.22621.0\ucrt" "/I$sdk\Include\10.0.22621.0\shared" "/I$sdk\Include\10.0.22621.0\um" /ISource/PlasticFatigue Tests/native_game_data_test.cpp Source/PlasticFatigue/Game/NativeGameData.cpp /Fe:Evidence/Tests/native_game_data_test.exe /Fo:Evidence/Tests/ /link "/LIBPATH:$vc\lib\x64" "/LIBPATH:$sdk\Lib\10.0.22621.0\ucrt\x64" "/LIBPATH:$sdk\Lib\10.0.22621.0\um\x64"
if($LASTEXITCODE -ne 0){throw 'Native game data compilation failed'}
& ./Evidence/Tests/native_game_data_test.exe Evidence/Tests/native-compiled-fields.csv Evidence/Tests/native-compiled-types.csv | Tee-Object Evidence/Tests/native-game-data.log
if($LASTEXITCODE -ne 0){throw 'Native game data tests failed'}
& python Tests/compare_native_catalog.py
if($LASTEXITCODE -ne 0){throw 'Compiled catalog differs from original decoded metadata'}
