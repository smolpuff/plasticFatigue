param([string]$ArchiveName='Candidate',[string]$PackageRoot='')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $root
if(-not $PackageRoot){$PackageRoot=Join-Path $root "Builds/$ArchiveName/Windows"}
$exe=Join-Path $PackageRoot 'PlasticFatigue/Binaries/Win64/PlasticFatigue.exe'
$started=[DateTime]::UtcNow
$run="Evidence/Runs/eos-connection-$($started.ToString('yyyyMMddTHHmmssfff'))"
New-Item -ItemType Directory -Force $run,Evidence/Tests | Out-Null
$process=$null
try {
    $process=Start-Process -FilePath $exe -ArgumentList @('-EOSHost','-EOSConnectionSmoke','-EOSForceRelay','-nullrhi','-nosound','-unattended',"-UserDir=$root/$run/Profile","-EOSReport=$root/$run/host.json","-abslog=$root/$run/host.log") -WindowStyle Hidden -PassThru
    $deadline=[DateTime]::UtcNow.AddSeconds(100)
    while(-not $process.HasExited){
        if([DateTime]::UtcNow -gt $deadline){throw 'EOS connection test timed out before producing a result'}
        Start-Sleep -Milliseconds 200
    }
    $process.WaitForExit()
    $file=Get-Item -LiteralPath "$run/host.json"
    if($file.LastWriteTimeUtc -lt $started){throw 'Stale EOS report'}
    $report=Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
    $result=[ordered]@{passed=($process.ExitCode -eq 0 -and $report.passed -and $report.signed_in -and $report.lobby_ready);recorded_utc=[DateTime]::UtcNow.ToString('o');artifacts=$run;inner_exe_sha256=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLower();report=$report;scope='Actual packaged EOS Connect DeviceID sign-in and hosted lobby; forced-relay configuration accepted. No remote peer, relay packet delivery or internet gameplay qualification.'}
    $result | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath Evidence/Tests/eos-connection-runtime.json
    $result | ConvertTo-Json -Depth 6
    if(-not $result.passed){
        Select-String -LiteralPath "$run/host.log" -SimpleMatch 'EOSConnectionSmoke' | ForEach-Object {$_.Line}
        throw 'Packaged EOS connection failed'
    }
} finally {
    if($process -and -not $process.HasExited){Stop-Process -Id $process.Id -Force}
}
