param([string]$GameExe='', [int]$Width=1920, [int]$Height=1080)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $root
$engine=if($GameExe){(Resolve-Path -LiteralPath $GameExe).Path}else{'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'}
$saved=if($GameExe){Join-Path (Split-Path (Split-Path (Split-Path $engine))) 'Saved'}else{Join-Path $root 'Saved'}
$started=[DateTime]::UtcNow
$run="Evidence/Runs/mechanical-hud-$($started.ToString('yyyyMMddTHHmmssfff'))"
New-Item -ItemType Directory -Force $run,Evidence/Tests | Out-Null
$process=$null
try {
    $arguments=@('-game','-GameplayFunctionSmoke','-MechanicalHUDSmoke','-RenderOffscreen','-windowed',"-ResX=$Width","-ResY=$Height",'-ForceRes','-nosound','-unattended','-ExecCmds="t.MaxFPS 30"',"-MechanicalHUDReport=$root/$run/result.json","-abslog=$root/$run/game.log")
    if(-not $GameExe){$arguments=@("$root/PlasticFatigue.uproject")+$arguments}
    $process=Start-Process -FilePath $engine -ArgumentList $arguments -WindowStyle Hidden -PassThru
    $deadline=[DateTime]::UtcNow.AddSeconds(180)
    while(-not $process.HasExited){
        if([DateTime]::UtcNow -gt $deadline){throw 'Integrated gameplay functions timed out'}
        Start-Sleep -Milliseconds 200
    }
    $process.WaitForExit()
    $file=Get-Item -LiteralPath "$run/result.json"
    if($file.LastWriteTimeUtc -lt $started){throw 'Stale gameplay report'}
    $report=Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
    if($process.ExitCode -ne 0 -or -not $report.passed){throw "Gameplay function checks failed at stage $($report.stage)"}
    foreach($bad in @('MechanicalHUDCheck .* FAIL','Fatal error:','LogMaterial: Error:','Failed to compile Material')){
        if(Select-String -LiteralPath "$run/game.log" -Pattern $bad -Quiet){throw "Integrated runtime error: $bad"}
    }
    foreach($name in 'hud_01_combot','hud_02_orbit','hud_03_projects'){
        $capture=Get-Item -LiteralPath "$saved/GameCaptures/$name.png"
        if($capture.LastWriteTimeUtc -lt $started){throw 'Stale engine capture'}
        Copy-Item -LiteralPath $capture.FullName -Destination $run
    }
    $result=[ordered]@{passed=$true;recorded_utc=[DateTime]::UtcNow.ToString('o');artifacts=$run;binary_sha256=(Get-FileHash $(if($GameExe){$engine}else{"$root/Binaries/Win64/UnrealEditor-PlasticFatigue.dll"}) -Algorithm SHA256).Hash.ToLower();width=$Width;height=$Height;packaged=[bool]$GameExe;report=$report;scope='Actual rendered mouse selection, arm commands, move, stop, pause, isolated save/load, layers and construction selection; no native visual parity claim'}
    $result | ConvertTo-Json -Depth 6 | Set-Content "Evidence/Tests/mechanical-hud-${Width}x${Height}-$(if($GameExe){'packaged'}else{'editor'}).json"
    $result | ConvertTo-Json -Depth 6
} catch {
    if(Test-Path "$run/game.log"){Get-Content "$run/game.log" -Tail 26}
    throw
} finally {
    if($process -and -not $process.HasExited){Stop-Process -Id $process.Id -Force}
}
