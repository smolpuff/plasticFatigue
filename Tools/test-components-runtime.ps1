param([string]$GameExe='')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $root
$engine=if($GameExe){(Resolve-Path -LiteralPath $GameExe).Path}else{'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'}
$saved=if($GameExe){Join-Path (Split-Path (Split-Path (Split-Path $engine))) 'Saved'}else{Join-Path $root 'Saved'}
$started=[DateTime]::UtcNow
$run="Evidence/Runs/components-$($started.ToString('yyyyMMddTHHmmssfff'))"
New-Item -ItemType Directory -Force $run,Evidence/Tests | Out-Null
$process=$null
try {
    $arguments=@('-game','-GameplayFunctionSmoke','-ComponentsSmoke','-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-nosound','-unattended','-ExecCmds="t.MaxFPS 30"',"-ComponentsReport=$root/$run/result.json","-abslog=$root/$run/game.log")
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
    foreach($bad in @('ComponentsCheck .* FAIL','Fatal error:','LogMaterial: Error:','Failed to compile Material')){
        if(Select-String -LiteralPath "$run/game.log" -Pattern $bad -Quiet){throw "Integrated runtime error: $bad"}
    }
    foreach($name in 'components_self_repair','components_power_pulse','components_enemy_cloak','components_advanced_arms','components_jet_pack_orbit','components_jet_pack_surface'){
        $capture=Get-Item -LiteralPath "$saved/GameCaptures/$name.png"
        if($capture.LastWriteTimeUtc -lt $started){throw 'Stale engine capture'}
        Copy-Item -LiteralPath $capture.FullName -Destination $run
    }
    $result=[ordered]@{passed=$true;recorded_utc=[DateTime]::UtcNow.ToString('o');artifacts=$run;binary_sha256=(Get-FileHash $(if($GameExe){$engine}else{"$root/Binaries/Win64/UnrealEditor-PlasticFatigue.dll"}) -Algorithm SHA256).Hash.ToLower();packaged=[bool]$GameExe;report=$report;scope='Actual rendered Unreal project game process with test-only native component inventory/targets; actual docking/refit/move/pulse controls, passive repair/speed/sonar, enemy camouflage presentation, advanced ranged-arm hits, explicit Jet Pack surface takeoff/hover/move/landing, surface/orbit travel and gap movement, and disk state. Not an original-runtime parity test.'}
    $result | ConvertTo-Json -Depth 6 | Set-Content Evidence/Tests/components-runtime.json
    $result | ConvertTo-Json -Depth 6
} catch {
    if(Test-Path "$run/game.log"){Get-Content "$run/game.log" -Tail 26}
    throw
} finally {
    if($process -and -not $process.HasExited){Stop-Process -Id $process.Id -Force}
}
