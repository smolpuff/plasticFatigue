param([int]$Port=28744,[string]$ArchiveName='Candidate')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $root
$exe=Join-Path $root "Builds/$ArchiveName/Windows/PlasticFatigue/Binaries/Win64/PlasticFatigue.exe"
$started=[DateTime]::UtcNow
$run="Evidence/Runs/lan-connections-$($started.ToString('yyyyMMddTHHmmssfff'))"
New-Item -ItemType Directory -Force $run,Evidence/Tests | Out-Null
$reports=@()
foreach($mode in 'client-leaves','host-leaves'){
    $processes=@()
    try {
        $base=@('-LANGameplaySmoke','-LANConnectionSmoke',"-LANEndpoint=127.0.0.1:$Port",'-RenderOffscreen','-windowed','-ResX=1280','-ResY=720','-ForceRes','-nosound','-unattended','-ExecCmds="t.MaxFPS 30"')
        if($mode -eq 'host-leaves'){$base+=@('-LANHostLeaves')}
        $processes+=Start-Process -FilePath $exe -ArgumentList ($base+@('-LANTestHost',"-LANReport=$root/$run/$mode-host.json","-abslog=$root/$run/$mode-host.log")) -WindowStyle Hidden -PassThru
        $ready=$false
        for($i=0;$i -lt 450;$i++){
            if((Test-Path "$run/$mode-host.log") -and (Select-String -LiteralPath "$run/$mode-host.log" -SimpleMatch 'NetworkStart Match host' -Quiet)){$ready=$true;break}
            if($processes[0].HasExited){throw 'Connection test host exited before listening'}
            Start-Sleep -Milliseconds 100
        }
        if(-not $ready){throw 'Connection test host did not listen'}
        $processes+=Start-Process -FilePath $exe -ArgumentList ($base+@("-LANReport=$root/$run/$mode-client.json","-abslog=$root/$run/$mode-client.log")) -WindowStyle Hidden -PassThru
        $deadline=[DateTime]::UtcNow.AddSeconds(80)
        while(@($processes | Where-Object {-not $_.HasExited}).Count -gt 0){
            if([DateTime]::UtcNow -gt $deadline){throw "Connection test timed out: $mode"}
            Start-Sleep -Milliseconds 200
        }
        foreach($process in $processes){$process.WaitForExit();if($process.ExitCode -ne 0){throw "Connection process failed: $($process.ExitCode)"}}
        foreach($role in 'host','client'){
            $file=Get-Item -LiteralPath "$run/$mode-$role.json"
            $report=Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
            if(-not $report.passed -or $file.LastWriteTimeUtc -lt $started){throw "Connection assertions failed: $mode $role"}
            if(Select-String -LiteralPath "$run/$mode-$role.log" -Pattern 'LANCheck .* FAIL|Fatal error:' -Quiet){throw 'Connection test runtime logged failure'}
            $reports+=$report
        }
    } catch {
        foreach($role in 'host','client'){if(Test-Path "$run/$mode-$role.log"){Get-Content "$run/$mode-$role.log" -Tail 18}}
        throw
    } finally {
        foreach($process in $processes){if(-not $process.HasExited){Stop-Process -Id $process.Id -Force}}
    }
    $Port++
}
$result=[ordered]@{passed=$true;recorded_utc=[DateTime]::UtcNow.ToString('o');artifacts=$run;inner_exe_sha256=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLower();client_departure_stops_units=$true;host_loss_freezes_client_and_rejects_orders=$true;leave_restores_prior_local_session=$true;reports=$reports;scope='Two rendered packaged processes in each departure direction over TCP loopback; reconnect, abrupt process crash and cable/router loss unqualified'}
$result | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath Evidence/Tests/lan-connections-runtime.json
$result | ConvertTo-Json -Depth 8
