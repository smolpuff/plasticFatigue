param([int]$Port=28743,[string]$ArchiveName='Candidate',[switch]$MirrorStart)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $root
$exe=Join-Path $root "Builds/$ArchiveName/Windows/PlasticFatigue/Binaries/Win64/PlasticFatigue.exe"
$started=[DateTime]::UtcNow
$run="Evidence/Runs/lan-$($started.ToString('yyyyMMddTHHmmssfff'))"
New-Item -ItemType Directory -Force $run,Evidence/Tests | Out-Null
$processes=@()
try {
    $base=@('-LANGameplaySmoke','-InputAudit',"-LANEndpoint=127.0.0.1:$Port",'-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-nosound','-unattended','-ExecCmds="t.MaxFPS 30"')
    if($MirrorStart){$base+='-MirrorStartSmoke'}
    $processes+=Start-Process -FilePath $exe -ArgumentList ($base+@('-LANTestHost',"-LANReport=$root/$run/host.json","-abslog=$root/$run/host.log")) -WindowStyle Hidden -PassThru
    $ready=$false
    for($i=0;$i -lt 450;$i++){
        if((Test-Path "$run/host.log") -and (Select-String -LiteralPath "$run/host.log" -SimpleMatch 'NetworkStart Match host' -Quiet)){$ready=$true;break}
        if($processes[0].HasExited){throw 'LAN host exited before listening'}
        Start-Sleep -Milliseconds 100
    }
    if(-not $ready){throw 'LAN host did not start listening'}
    $processes+=Start-Process -FilePath $exe -ArgumentList ($base+@("-LANReport=$root/$run/client.json","-abslog=$root/$run/client.log")) -WindowStyle Hidden -PassThru
    $deadline=[DateTime]::UtcNow.AddSeconds(240)
    while(@($processes | Where-Object {-not $_.HasExited}).Count -gt 0){
        if([DateTime]::UtcNow -gt $deadline){throw 'LAN rendered processes timed out'}
        Start-Sleep -Milliseconds 200
    }
    foreach($process in $processes){$process.WaitForExit();if($process.ExitCode -ne 0){throw "LAN game process failed: $($process.ExitCode)"}}
    $reports=@()
    foreach($name in 'host','client'){
        $file=Get-Item -LiteralPath "$run/$name.json"
        if($file.LastWriteTimeUtc -lt $started){throw "Stale LAN report $name"}
        $report=Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
        if(-not $report.passed -or $report.tick -lt 100){throw "LAN gameplay assertions failed: $name stage $($report.stage)"}
        $reports+=$report
        foreach($bad in @('LANCheck .* FAIL','Fatal error:','LogMaterial: Error:','Failed to compile Material')){
            if(Select-String -LiteralPath "$run/$name.log" -Pattern $bad -Quiet){throw "LAN runtime error in ${name}: $bad"}
        }
        foreach($phase in 'recovery','complete'){
            $capture=Get-Item -LiteralPath "Builds/$ArchiveName/Windows/PlasticFatigue/Saved/GameCaptures/lan_${name}_$phase.png"
            if($capture.LastWriteTimeUtc -lt $started){throw "Stale LAN capture $name $phase"}
            Copy-Item -LiteralPath $capture.FullName -Destination $run
        }
    }
    if(@($reports | Select-Object -ExpandProperty hash -Unique).Count -ne 1 -or @($reports | Select-Object -ExpandProperty tick -Unique).Count -ne 1){throw 'LAN final states differ'}
    if(@($reports | Select-Object -ExpandProperty player -Unique).Count -ne 2){throw 'LAN ownership slots are not distinct'}
    $result=[ordered]@{passed=$true;recorded_utc=[DateTime]::UtcNow.ToString('o');started_utc=$started.ToString('o');artifacts=$run;inner_exe_sha256=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLower();rendered_processes=2;menu_host_join=$true;both_players_build_and_produce=$true;three_layer_movement=$true;foreign_arm_recovery_and_combat=(!$MirrorStart);mirror_faction_defaults=[bool]$MirrorStart;ownership_enforced=$true;reports=$reports;scope='Real rendered packaged host and client on TCP loopback; LAN UI implemented, separate-machine LAN/router, internet/EOS, reconnect and 4/8 players remain unqualified'}
    $reportName=if($MirrorStart){"lan-mirror-runtime"}else{"lan-runtime"}
    $result | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath "Evidence/Tests/$reportName.json"
    $result | ConvertTo-Json -Depth 8
} catch {
    foreach($name in 'host','client'){if(Test-Path "$run/$name.log"){Get-Content -LiteralPath "$run/$name.log" -Tail 22}}
    throw
} finally {
    # Only this harness's own processes; never a user's running game.
    foreach($process in $processes){if(-not $process.HasExited){Stop-Process -Id $process.Id -Force}}
}
