param([string]$GameExe='', [switch]$Delivered)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$engine=if($GameExe){(Resolve-Path -LiteralPath $GameExe).Path}else{'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'}
$run=Join-Path $root ('Evidence/Runs/crew-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfff'))
New-Item -ItemType Directory -Path $run | Out-Null
$report=Join-Path $run 'result.json'
$log=Join-Path $run 'game.log'
$argsList=@('-game','-CrewPresentationSmoke',"-CrewReport=$report","-CrewCaptureDir=$run","-abslog=$log","-UserDir=$run/Profile",'-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-unattended','-nosound','-ExecCmds="t.MaxFPS 30"')
if(!$GameExe){$argsList=@("$root/PlasticFatigue.uproject")+$argsList}
$process=Start-Process -FilePath $engine -ArgumentList $argsList -WindowStyle Hidden -PassThru
try {
    if(!$process.WaitForExit(180000)){throw "Crew presentation timed out. See $log"}
    $result=Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
    if($process.ExitCode -ne 0 -or !$result.passed){throw "Crew presentation failed at stage $($result.stage). $($result.detail). See $log"}
    if(Select-String -LiteralPath $log -Pattern 'Fatal error:|Failed to compile Material|LogMaterial: Error:|Ensure condition failed:' -Quiet){throw "Unreal runtime error. See $log"}
    foreach($name in 'crew_01_field','crew_02_evacuation'){
        if((Get-Item -LiteralPath "$run/$name.png").Length -lt 1024){throw "Missing crew capture $name"}
    }
    $binary=if($Delivered){Join-Path (Split-Path $engine) 'PlasticFatigue/Binaries/Win64/PlasticFatigue.exe'}elseif($GameExe){$engine}else{"$root/Binaries/Win64/UnrealEditor-PlasticFatigue.dll"}
    $evidence=[ordered]@{passed=$true;packaged=[bool]$GameExe;binary_sha256=(Get-FileHash $binary).Hash.ToLower();artifacts=$run;report=$result}
    $suffix=if($Delivered){'delivered'}elseif($GameExe){'packaged'}else{'editor'}
    $evidence | ConvertTo-Json -Depth 5 | Set-Content "$root/Evidence/Tests/crew-presentation-$suffix.json"
    $evidence | ConvertTo-Json -Depth 5
} finally {
    if(!$process.HasExited){Stop-Process -Id $process.Id -Force}
}
