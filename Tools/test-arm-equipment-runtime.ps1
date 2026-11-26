param([string]$GameExe='')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$run=Join-Path $root ('Evidence/Runs/arm-equipment-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfff'))
New-Item -ItemType Directory -Path $run | Out-Null
$editor='C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$exe=if($GameExe){(Resolve-Path -LiteralPath $GameExe).Path}else{$editor}
$arguments=@('-game','-GameplayFunctionSmoke','-ArmEquipmentSmoke',"-ArmEquipmentReport=$run/result.json","-ArmCaptureDir=$run","-abslog=$run/game.log","-UserDir=$run/Profile",'-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-unattended','-nosound','-ExecCmds="t.MaxFPS 30"')
if(!$GameExe){$arguments=@("$root/PlasticFatigue.uproject")+$arguments}
$process=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru
try {
    if(!$process.WaitForExit(180000)){throw "Timeout. See $run/game.log"}
    $report=Get-Content -LiteralPath "$run/result.json" -Raw | ConvertFrom-Json
    if(!$report.passed -or $process.ExitCode -ne 0){throw "Stage $($report.stage) failed: $($report.detail). See $run"}
    if(Select-String -LiteralPath "$run/game.log" -Pattern 'Fatal error:|Ensure condition failed:|Failed to compile Material' -Quiet){throw "Unreal diagnostics failed. See $run"}
    foreach($capture in 'arms_01_katana_kshield','arms_02_axe_eshield','arms_03_melee'){
        if((Get-Item -LiteralPath "$run/$capture.png").Length -lt 1024){throw "Missing capture $capture"}
    }
    $binary=if($GameExe){$exe}else{"$root/Binaries/Win64/UnrealEditor-PlasticFatigue.dll"}
    $evidence=[ordered]@{passed=$true;packaged=[bool]$GameExe;binary_sha256=(Get-FileHash $binary).Hash.ToLower();artifacts=$run;report=$report}
    $evidence | ConvertTo-Json -Depth 4 | Set-Content "$root/Evidence/Tests/arm-equipment-runtime.json"
    $evidence | ConvertTo-Json -Depth 4
} finally {
    if(!$process.HasExited){Stop-Process -Id $process.Id -Force}
}
