param(
    [ValidateSet('Art','Editor','Import','Package','Smoke','CombatSmoke','CameraSmoke','ControlSmoke','MatchSmoke','All')][string]$Stage = 'All',
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [string]$Blender = 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe',
    [ValidateRange(0,100)][int]$Stress = 0,
    [switch]$Benchmark,
    [ValidatePattern('^[a-z0-9-]*$')][string]$RunTag = '',
    [ValidateRange(640,7680)][int]$Width = 2560,
    [ValidateRange(480,4320)][int]$Height = 1440
)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$project = Join-Path $projectRoot 'PlasticFatigue.uproject'
$logs = Join-Path $projectRoot 'Evidence\Logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
Set-Location -LiteralPath $projectRoot

function Invoke-Logged([string]$Executable, [string[]]$Arguments, [string]$Name) {
    if (-not (Test-Path -LiteralPath $Executable)) { throw "Missing tool: $Executable" }
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $log = Join-Path $logs "$Name-$stamp.log"
    [pscustomobject]@{executable=$Executable;arguments=$Arguments;started_utc=[DateTime]::UtcNow.ToString('o')} |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$log.command.json" -Encoding utf8
    & $Executable @Arguments 2>&1 | Tee-Object -FilePath $log
    $script:lastToolLog = $log
    $code = $LASTEXITCODE
    if ($code -ne 0) { throw "$Name failed with exit $code; see $log" }
}

if ($Stage -in @('Art','All')) {
    Invoke-Logged $Blender @('--background','--factory-startup','--python-exit-code','1','--python',"$projectRoot\Tools\Art\build_mech.py") 'blender'
    Invoke-Logged $Blender @('--background','--factory-startup','--python-exit-code','1','--python',"$projectRoot\Tools\Art\build_projectile.py") 'projectile-art'
    Invoke-Logged $Blender @('--background','--factory-startup','--disable-autoexec',"$projectRoot\Art\External\PolyHaven\hidden_alley_scene\source\ph_hidden_alley.blend",'--python-exit-code','1','--python',"$projectRoot\Tools\Art\export_alley.py") 'environment-art'
    & python "$projectRoot\Tools\Art\build_audio.py"
    if($LASTEXITCODE -ne 0){throw 'Audio generation failed'}
}
if ($Stage -in @('Editor','All')) {
    Invoke-Logged "$EngineRoot\Engine\Build\BatchFiles\Build.bat" @('PlasticFatigueEditor','Win64','Development',$project,'-WaitMutex','-NoHotReloadFromIDE','-NoUBA') 'editor-build'
}
if ($Stage -in @('Import','All')) {
    Invoke-Logged "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" @($project,"-ExecutePythonScript=$projectRoot\Tools\Unreal\build_scene.py",'-unattended','-nop4','-nosplash','-nullrhi',"-abslog=$logs\scene-editor.log") 'import'
    if (-not (Test-Path -LiteralPath "$projectRoot\Content\VisualProof\VisualProofLevel.umap")) { throw 'Missing generated map' }
    $import = Get-Content -Raw -LiteralPath "$projectRoot\Evidence\import-result.json" | ConvertFrom-Json
    if ($import.editor_import -ne 'PASS') { throw 'Import validation did not finish successfully' }
    Invoke-Logged "$EngineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" @($project,"-ExecutePythonScript=$projectRoot\Tools\Unreal\finalize_scene.py",'-unattended','-nop4','-nosplash','-nullrhi',"-abslog=$logs\finalize-scene.log") 'finalize-scene'
    if(-not(Select-String -LiteralPath "$logs\finalize-scene.log" -SimpleMatch 'PF_FINALIZE_SCENE_PASS' -Quiet)){throw 'Scene finalization failed'}
}
if ($Stage -in @('Package','All')) {
    $import = Get-Content -Raw -LiteralPath "$projectRoot\Evidence\import-result.json" | ConvertFrom-Json
    if ($import.editor_import -ne 'PASS') { throw 'Cannot package an unvalidated import' }
    Invoke-Logged "$EngineRoot\Engine\Build\BatchFiles\RunUAT.bat" @('BuildCookRun',"-project=$project",'-noP4','-platform=Win64','-clientconfig=Development','-build','-cook','-stage','-pak','-iostore','-archive',"-archivedirectory=$projectRoot\Builds\VisualProof",'-utf8output','-unattended','-nocompileeditor','-UbtArgs=-NoUBA') 'package'
    if(Select-String -LiteralPath $script:lastToolLog -SimpleMatch 'Failed to compile Material' -Quiet){throw 'Packaged material compilation failed'}
}
if ($Stage -in @('Smoke','All')) {
    $exe = "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue.exe"
    $started = [DateTime]::UtcNow
    $mode = if ($Benchmark -or $Stress -gt 0) { 'benchmark' } else { 'smoke' }
    $runLabel = "$mode-$Width-$Height-$Stress"
    if($RunTag){$runLabel += "-$RunTag"}
    $runtimeArgs = @('-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",'-ForceRes','-nosplash','-ProofSmoke',"-ProofStress=$Stress",'-unattended',"-abslog=$logs\$runLabel.log")
    if ($Benchmark) { $runtimeArgs += '-ProofBenchmark' }
    Invoke-Logged $exe $runtimeArgs 'runtime'
    $result = "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue\Saved\proof-smoke.json"
    if (-not (Test-Path -LiteralPath $result)) { throw "Runtime result missing: $result" }
    if ((Get-Item -LiteralPath $result).LastWriteTimeUtc -lt $started) { throw 'Stale runtime result; this run produced no result' }
    $data = Get-Content -Raw -LiteralPath $result | ConvertFrom-Json
    $data | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$projectRoot\Evidence\$runLabel.json" -Encoding utf8
    if (-not $data.passed) { throw 'Runtime smoke assertions failed' }
    $archive = "$projectRoot\Evidence\Runs\$runLabel"
    New-Item -ItemType Directory -Force -Path "$archive\ProofCaptures" | Out-Null
    Copy-Item -LiteralPath $result -Destination "$archive\proof-smoke.json"
    Copy-Item -LiteralPath "$(Split-Path -Parent $result)\proof-frames.csv" -Destination "$archive\proof-frames.csv"
    Copy-Item -LiteralPath "$logs\$runLabel.log" -Destination "$archive\runtime.log"
    $captureNames = if ($mode -eq 'benchmark') { if ($Stress -gt 0) { @('06_stress') } else { @('06_benchmark') } } else { @('01_strategic','02_medium','03_exploded','04_detached','05_macro') }
    foreach ($captureName in $captureNames) {
        Copy-Item -LiteralPath "$(Split-Path -Parent $result)\ProofCaptures\$captureName.png" -Destination "$archive\ProofCaptures\$captureName.png"
    }
    & python "$projectRoot\Tests\validate_runtime.py" --saved $archive --log "$archive\runtime.log" --models ($Stress+1) --width $Width --height $Height --output "$projectRoot\Evidence\verification-$runLabel.json"
    if ($LASTEXITCODE -ne 0) { throw 'Packaged runtime artifact validation failed' }
}

if ($Stage -eq 'CombatSmoke') {
    $saved = "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue\Saved"
    $archive = "$projectRoot\Evidence\Runs\combat-$Width-$Height"
    $started = [DateTime]::UtcNow
    Invoke-Logged "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue.exe" @('-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",'-ForceRes','-CombatSmoke','-unattended',"-abslog=$logs\combat-runtime.log") 'combat-runtime'
    $result = Join-Path $saved 'combat-smoke.json'
    if ((Get-Item -LiteralPath $result).LastWriteTimeUtc -lt $started) { throw 'Stale combat result' }
    $data = Get-Content -Raw -LiteralPath $result | ConvertFrom-Json
    New-Item -ItemType Directory -Force "$archive\ProofCaptures" | Out-Null
    Copy-Item -LiteralPath $result -Destination $archive
    Copy-Item -LiteralPath "$logs\combat-runtime.log" -Destination "$archive\runtime.log"
    Get-ChildItem -LiteralPath "$saved\ProofCaptures" -Filter 'combat_*.png' | Copy-Item -Destination "$archive\ProofCaptures"
    if (-not $data.passed) { throw 'Combat runtime checks failed; see archived runtime.log' }
    & python "$projectRoot\Tests\validate_combat_runtime.py" --saved $archive --width $Width --height $Height
    if($LASTEXITCODE -ne 0){throw 'Combat artifact/renderer validation failed'}
}
if ($Stage -eq 'CameraSmoke') {
    $saved = "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue\Saved"
    $archive = "$projectRoot\Evidence\Runs\camera-$Width-$Height"
    $started = [DateTime]::UtcNow
    Invoke-Logged "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue.exe" @('-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",'-ForceRes','-CameraSmoke','-unattended',"-abslog=$logs\camera-runtime.log") 'camera-runtime'
    if ((Get-Item -LiteralPath "$saved\camera-smoke.json").LastWriteTimeUtc -lt $started) {throw 'Stale camera result'}
    New-Item -ItemType Directory -Force "$archive\ProofCaptures" | Out-Null
    Copy-Item -LiteralPath "$saved\camera-smoke.json" -Destination $archive
    Copy-Item -LiteralPath "$logs\camera-runtime.log" -Destination "$archive\runtime.log"
    Get-ChildItem -LiteralPath "$saved\ProofCaptures" -Filter 'camera_*.png' | Copy-Item -Destination "$archive\ProofCaptures"
    & python "$projectRoot\Tests\validate_camera_runtime.py" --saved $archive --width $Width --height $Height
    if($LASTEXITCODE -ne 0){throw 'Camera runtime validation failed'}
}
if ($Stage -eq 'MatchSmoke') {
    $started=[DateTime]::UtcNow
    Invoke-Logged "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue.exe" @('-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",'-ForceRes','-MatchSmoke','-unattended',"-abslog=$logs\match-runtime.log") 'match-runtime'
    $result="$projectRoot\Builds\VisualProof\Windows\PlasticFatigue\Saved\match-smoke.json"
    if((Get-Item -LiteralPath $result).LastWriteTimeUtc -lt $started){throw 'Stale match result'}
    $data=Get-Content -LiteralPath $result -Raw | ConvertFrom-Json
    if(-not $data.passed -or $data.tick -ne 90 -or $data.layers -ne 3 -or $data.entities -ne 3){throw 'Match infrastructure assertions failed'}
    if(-not(Select-String -LiteralPath "$logs\match-runtime.log" -SimpleMatch 'MatchSmoke PASS' -Quiet)){throw 'Missing runtime pass marker'}
    Copy-Item -LiteralPath $result -Destination "$projectRoot\Evidence\Tests\match-runtime.json"
}
if ($Stage -eq 'ControlSmoke') {
    $saved = "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue\Saved"
    $archive = "$projectRoot\Evidence\Runs\controls-$Width-$Height"
    $started = [DateTime]::UtcNow
    Invoke-Logged "$projectRoot\Builds\VisualProof\Windows\PlasticFatigue.exe" @('-windowed','-RenderOffscreen',"-ResX=$Width","-ResY=$Height",'-ForceRes','-ControlSmoke','-unattended',"-abslog=$logs\controls-runtime.log") 'controls-runtime'
    if ((Get-Item -LiteralPath "$saved\control-smoke.json").LastWriteTimeUtc -lt $started) {throw 'Stale controls result'}
    New-Item -ItemType Directory -Force "$archive\ProofCaptures" | Out-Null
    Copy-Item -LiteralPath "$saved\control-smoke.json" -Destination $archive
    Copy-Item -LiteralPath "$logs\controls-runtime.log" -Destination "$archive\runtime.log"
    Get-ChildItem -LiteralPath "$saved\ProofCaptures" -Filter 'controls_*.png' | Copy-Item -Destination "$archive\ProofCaptures"
    & python "$projectRoot\Tests\validate_controls_runtime.py" --saved $archive --width $Width --height $Height
    if($LASTEXITCODE -ne 0){throw 'Controls runtime validation failed'}
}
