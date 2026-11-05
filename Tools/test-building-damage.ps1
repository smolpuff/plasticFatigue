$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$vc = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207'
$sdk = 'C:\Program Files (x86)\Windows Kits\10'
New-Item -ItemType Directory -Force Evidence/Tests | Out-Null
& "$vc\bin\Hostx64\x64\cl.exe" /nologo /EHsc /std:c++20 /MT "/I$vc\include" "/I$sdk\Include\10.0.22621.0\ucrt" "/I$sdk\Include\10.0.22621.0\shared" "/I$sdk\Include\10.0.22621.0\um" /ISource/PlasticFatigue Tests/building_damage_test.cpp /Fe:Evidence/Tests/building_damage_test.exe /Fo:Evidence/Tests/building_damage_test.obj /link "/LIBPATH:$vc\lib\x64" "/LIBPATH:$sdk\Lib\10.0.22621.0\ucrt\x64" "/LIBPATH:$sdk\Lib\10.0.22621.0\um\x64"
if($LASTEXITCODE -ne 0){throw 'Building damage test compile failed'}
& ./Evidence/Tests/building_damage_test.exe
if($LASTEXITCODE -ne 0){throw 'Building damage tests failed'}
