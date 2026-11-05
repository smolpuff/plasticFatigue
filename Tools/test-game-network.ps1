param([int]$Port=28741,[switch]$Render)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $root
$exe=Join-Path $root 'Builds/Development/Windows/PlasticFatigue/Binaries/Win64/PlasticFatigue.exe'
New-Item -ItemType Directory -Force Evidence/Tests,Evidence/Logs | Out-Null
$started=[DateTime]::UtcNow
$run="Evidence/Runs/network-$($started.ToString('yyyyMMddTHHmmssfff'))"
New-Item -ItemType Directory -Path $run | Out-Null
$processes=@()
try {
    $renderArgs=if($Render){@('-RenderOffscreen','-windowed','-ResX=1280','-ResY=720','-ForceRes','-nosound')}else{@('-nullrhi','-nosound')}
    $base=@('-NetworkMatchSmoke',"-MatchPort=$Port",'-unattended')
    $hostLog="$root/$run/host.log"
    $hostArgs=$base+@('-nullrhi','-nosound','-MatchListen',"-NetworkReport=$root/$run/host.json","-abslog=$hostLog")
    $processes+=Start-Process -FilePath $exe -ArgumentList $hostArgs -WindowStyle Hidden -PassThru
    $ready=$false
    for($i=0;$i -lt 150;$i++){
        if((Test-Path -LiteralPath $hostLog) -and (Select-String -LiteralPath $hostLog -SimpleMatch 'NetworkStart Match host' -Quiet)){$ready=$true;break}
        if($processes[0].HasExited){throw 'Network host exited before listening'}
        Start-Sleep -Milliseconds 100
    }
    if(-not $ready){throw 'Network host did not start listening'}
    # Failed handshakes must not permanently consume the seven remote slots.
    foreach($attempt in 1..9){
        $probe=[Net.Sockets.TcpClient]::new()
        try{
            # Correct frame/checksum, invalid empty build handshake. This must
            # reach semantic Hello rejection rather than fail framing first.
            $badHello=[byte[]](0x50,0x46,0x4e,0x31,1,0,1,0,0,0,0,0,0x25,0x23,0x22,0x84,0xe4,0x9c,0xf2,0xcb)
            $probe.Connect('127.0.0.1',$Port);$probe.GetStream().Write($badHello,0,$badHello.Length)
            $observed=$false
            for($wait=0;$wait -lt 150;$wait++){
                if(@(Select-String -LiteralPath $hostLog -SimpleMatch 'Rejected malformed/role-invalid packet').Count -ge $attempt){$observed=$true;break}
                if($processes[0].HasExited){throw 'Host exited during malformed handshake probes'}
                Start-Sleep -Milliseconds 100
            }
            if(-not $observed){throw "Host did not reject handshake probe $attempt"}
        }finally{$probe.Dispose()}
    }
    Start-Sleep -Milliseconds 200
    foreach($index in 1,2){
        $args=$base+$renderArgs+@('-MatchJoin=127.0.0.1',"-NetworkReport=$root/$run/client$index.json","-abslog=$root/$run/client$index.log")
        $processes+=Start-Process -FilePath $exe -ArgumentList $args -WindowStyle Hidden -PassThru
    }
    $deadline=[DateTime]::UtcNow.AddSeconds(70)
    while(@($processes | Where-Object {-not $_.HasExited}).Count -gt 0){
        if([DateTime]::UtcNow -gt $deadline){throw 'Network match processes timed out'}
        Start-Sleep -Milliseconds 200
    }
    foreach($process in $processes){$process.WaitForExit();if($process.ExitCode -ne 0){throw "Network process $($process.Id) failed: $($process.ExitCode)"}}
    $reports=@()
    foreach($name in 'host','client1','client2'){
        $path="$run/$name.json"
        if((Get-Item -LiteralPath $path).LastWriteTimeUtc -lt $started){throw "Stale network report $name"}
        $report=Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
        if(-not $report.passed -or $report.tick -ne 180){throw "Failed network assertions $name"}
        $reports+=$report
        Copy-Item -LiteralPath $path -Destination "Evidence/Tests/network-$name.json"
        Copy-Item -LiteralPath "$run/$name.log" -Destination "Evidence/Logs/network-$name.log"
    }
    if(@($reports | Select-Object -ExpandProperty hash -Unique).Count -ne 1){throw 'Network peers have different final state hashes'}
    if(@($reports | Select-Object -ExpandProperty player -Unique).Count -ne 3){throw 'Network player slots are not distinct'}
    $rejectedProbes=@(Select-String -LiteralPath $hostLog -SimpleMatch 'Rejected malformed/role-invalid packet').Count
    if($rejectedProbes -ne 9){throw "Expected9 rejected handshake probes; observed $rejectedProbes"}
    $result=[ordered]@{passed=$true;started_utc=$started.ToString('o');artifacts=$run;process_ids=@($processes.Id);processes=3;remote_clients=2;rejected_handshake_probes=$rejectedProbes;rendered_clients=$(if($Render){2}else{0});host_renderer='NullRHI';endpoint="127.0.0.1:$Port";reports=$reports;scope='Real separate UE processes over TCP loopback; no original protocol or 4/8-client LAN/mode qualification'}
    $result | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath Evidence/Tests/network-processes.json
    $result | ConvertTo-Json -Depth 8
} finally {
    # Only processes launched by this invocation; never other running games.
    foreach($process in $processes){if(-not $process.HasExited){Stop-Process -Id $process.Id -Force}}
}
