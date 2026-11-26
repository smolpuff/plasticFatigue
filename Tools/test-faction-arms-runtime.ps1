param([string]$GameExe='', [int[]]$Factions=@(0,1,2))
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$run=Join-Path $root ('Evidence/Runs/faction-arms-'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfff'))
$exe=if($GameExe){(Resolve-Path -LiteralPath $GameExe).Path}else{'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'}
$binary=if($GameExe){$exe}else{"$root/Binaries/Win64/UnrealEditor-PlasticFatigue.dll"}
$reports=@()
foreach($faction in $Factions){
    $out=Join-Path $run "$faction"
    New-Item -ItemType Directory -Path $out -Force | Out-Null
    $flags=@('-game','-GameplayFunctionSmoke',"-FactionArmSmoke=$faction","-FactionArmReport=$out/result.json","-ArmCaptureDir=$out","-abslog=$out/game.log","-UserDir=$out/Profile",'-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-unattended','-nosound','-ExecCmds="t.MaxFPS 30"')
    if(!$GameExe){$flags=@("$root/PlasticFatigue.uproject")+$flags}
    $process=Start-Process -FilePath $exe -ArgumentList $flags -WindowStyle Hidden -PassThru
    try {
        if(!$process.WaitForExit(240000)){throw "Faction $faction timed out. See $out"}
        $report=Get-Content -LiteralPath "$out/result.json" -Raw | ConvertFrom-Json
        if(!$report.passed -or $process.ExitCode -ne 0){throw "Faction $faction failed. $($report | ConvertTo-Json -Compress). See $out"}
        if(Select-String -LiteralPath "$out/game.log" -Pattern 'Fatal error:|Ensure condition failed:|Failed to compile Material' -Quiet){throw "Unreal diagnostic in $out/game.log"}
        $expected=@(7,6,8)[$faction]
        for($i=0;$i -lt $expected;$i++){
            $name='faction_{0}_{1:d2}.png' -f $faction,$i
            if((Get-Item -LiteralPath (Join-Path $out $name)).Length -lt 1024){throw "Missing rendered arm $name"}
        }
        $reports+= $report
    } finally {if(!$process.HasExited){Stop-Process -Id $process.Id -Force}}
}
$result=[ordered]@{passed=$true;packaged=[bool]$GameExe;binary_sha256=(Get-FileHash $binary).Hash.ToLower();artifacts=$run;factions=$Factions;reports=$reports}
if(($Factions -join ',') -eq '0,1,2'){
    $result | ConvertTo-Json -Depth 8 | Set-Content "$root/Evidence/Tests/faction-arms-runtime.json"
}
$result | ConvertTo-Json -Depth 8
