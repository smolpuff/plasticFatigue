param([ValidateSet('Editor','Map','Package','DataTest','IntegrationTest','ControlsTest','CombinedTest','WorldTest','BuildingTest','WindowTest','BaseTest','WorkshopTest','AssemblyTest','WeaponsTest','ElevatorTest','SalvageTest','TechnologyTest','FactionModelsTest','DirectorModelsTest','ReconTest','RecoveryTest','FieldRecoveryTest')][string]$Stage='Package',[ValidateSet('Development','Combined','Candidate','BaseCandidate','CombatHUDCandidate','HUDRefreshCandidate')][string]$ArchiveName='CombatHUDCandidate')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $root
$engine='C:\Program Files\Epic Games\UE_5.8'
$project=Join-Path $root 'PlasticFatigue.uproject'
New-Item -ItemType Directory -Force Evidence/Logs,Evidence/Tests | Out-Null
if($Stage -in @('Editor','Package')){
 python Tools/stamp-network-build.py
 if($LASTEXITCODE -ne 0){throw 'Network build stamp failed'}
}
if($Stage -eq 'Editor'){
 & "$engine\Engine\Build\BatchFiles\Build.bat" PlasticFatigueEditor Win64 Development $project -WaitMutex -NoHotReloadFromIDE -NoUBA -MaxParallelActions=2 > Evidence/Logs/game-editor-build.log 2>&1
 if($LASTEXITCODE -ne 0){Get-Content Evidence/Logs/game-editor-build.log -Tail 45;throw 'Game editor build failed'}
 Get-Content Evidence/Logs/game-editor-build.log -Tail 8
}
if($Stage -eq 'Package'){
 # Separate development archive; existing accepted visual-proof build is retained.
 # No Blender/art regeneration, proof controls or original payloads are involved.
 & "$engine\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -iostore -archive "-archivedirectory=$root\Builds\$ArchiveName" -utf8output -unattended -nocompileeditor '-UbtArgs=-NoUBA -MaxParallelActions=2' > Evidence/Logs/game-package.log 2>&1
 if($LASTEXITCODE -ne 0){Get-Content Evidence/Logs/game-package.log -Tail 45;throw 'Development game package failed'}
 if(Select-String -LiteralPath Evidence/Logs/game-package.log -SimpleMatch "Failed to compile Material" -Quiet){throw "Cooked material compilation failed"}
 Get-Content Evidence/Logs/game-package.log -Tail 8
}
if($Stage -eq 'Map'){
 & "$engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project "-ExecutePythonScript=$root\Tools\Unreal\build_game_map.py" -nullrhi -unattended -nop4 -nosplash "-abslog=$root\Evidence\Logs\game-map.log" > Evidence/Logs/game-map-launch.log 2>&1
 if($LASTEXITCODE -ne 0 -or -not(Select-String -LiteralPath Evidence/Logs/game-map.log -SimpleMatch 'PF_GAME_MAP_PASS' -Quiet)){throw 'Game map generation failed'}
}
if($Stage -eq 'DirectorModelsTest'){
 $started=[DateTime]::UtcNow
 $exe="$root/Builds/$ArchiveName/Windows/PlasticFatigue/Binaries/Win64/PlasticFatigue.exe"
 $p=Start-Process -FilePath $exe -ArgumentList @('-DirectorModelsCapture','-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-unattended',"-abslog=$root/Evidence/Logs/director-models-runtime.log") -WindowStyle Hidden -Wait -PassThru
 if($p.ExitCode -ne 0){throw "Director model runtime failed: $($p.ExitCode)"}
 $saved="$root/Builds/$ArchiveName/Windows/PlasticFatigue/Saved"
 $result=Get-Item -LiteralPath "$saved/director-models.json"
 if($result.LastWriteTimeUtc -lt $started){throw 'Stale director model result'}
 $data=Get-Content -LiteralPath $result.FullName -Raw | ConvertFrom-Json
 if(-not $data.passed){throw 'Director model runtime checks failed'}
 New-Item -ItemType Directory -Force Evidence/Runs/director-models | Out-Null
 foreach($style in 1..3){foreach($view in @('front','side','back','rts','head_detail','hand_detail','assembly','ranged_modules','detached')){
  $frame=Get-Item -LiteralPath "$saved/GameCaptures/director_${style}_$view.png"
  if($frame.LastWriteTimeUtc -lt $started){throw "Stale director capture: $($frame.Name)"}
  Copy-Item -LiteralPath $frame.FullName -Destination Evidence/Runs/director-models
 }}
 foreach($bad in @('Fatal error:','LogMaterial: Error:','Failed to compile Material','Missing director part','Invalid material [','Failed to find object')){if(Select-String -LiteralPath Evidence/Logs/director-models-runtime.log -Pattern $bad -SimpleMatch -Quiet){throw "Director runtime error: $bad"}}
 Copy-Item -LiteralPath $result.FullName -Destination Evidence/Tests/director-models-runtime.json
 $data | ConvertTo-Json
}
if($Stage -in @('IntegrationTest','ControlsTest','CombinedTest','WorldTest','BuildingTest','WindowTest','BaseTest','WorkshopTest','AssemblyTest','WeaponsTest','ElevatorTest','SalvageTest','TechnologyTest','FactionModelsTest','ReconTest','RecoveryTest','FieldRecoveryTest')){
 $started=[DateTime]::UtcNow
 $exe="$root\Builds\$ArchiveName\Windows\PlasticFatigue\Binaries\Win64\PlasticFatigue.exe"
 $kind=if($Stage -eq 'FieldRecoveryTest'){'field-recovery'}elseif($Stage -eq 'RecoveryTest'){'recovery'}elseif($Stage -eq 'ReconTest'){'recon'}elseif($Stage -eq 'IntegrationTest'){'integrated-match'}elseif($Stage -eq 'WindowTest'){'window1080'}elseif($Stage -eq 'FactionModelsTest'){'faction-models'}elseif($Stage -eq 'TechnologyTest'){'technology'}elseif($Stage -eq 'SalvageTest'){'salvage'}elseif($Stage -eq 'ElevatorTest'){'elevator'}elseif($Stage -eq 'WeaponsTest'){'part-weapons'}elseif($Stage -eq 'AssemblyTest'){'assembly'}elseif($Stage -eq 'WorkshopTest'){'workshop'}elseif($Stage -eq 'BaseTest'){'base-economy'}elseif($Stage -eq 'BuildingTest'){'building'}elseif($Stage -eq 'WorldTest'){'layer-world'}elseif($Stage -eq 'CombinedTest'){'combined-demo'}else{'rts-controls'}
 $args=if($Stage -eq 'WindowTest'){@('-Window1080Smoke','-nosound')}elseif($Stage -eq 'IntegrationTest'){@('-IntegratedMatchSmoke','-nullrhi','-nosound')}else{@($(if($Stage -eq 'FieldRecoveryTest'){'-FieldRecoveryCapture'}elseif($Stage -eq 'RecoveryTest'){'-RecoveryCapture'}elseif($Stage -eq 'ReconTest'){'-ReconCapture'}elseif($Stage -eq 'FactionModelsTest'){'-FactionModelsCapture'}elseif($Stage -eq 'TechnologyTest'){'-TechnologyCapture'}elseif($Stage -eq 'SalvageTest'){'-SalvageCapture'}elseif($Stage -eq 'ElevatorTest'){'-ElevatorCapture'}elseif($Stage -eq 'WeaponsTest'){'-PartWeaponsCapture'}elseif($Stage -eq 'AssemblyTest'){'-AssemblyCapture'}elseif($Stage -eq 'WorkshopTest'){'-WorkshopCapture'}elseif($Stage -eq 'BaseTest'){'-BaseEconomyCapture'}elseif($Stage -eq 'BuildingTest'){'-BuildingSmoke'}elseif($Stage -eq 'WorldTest'){'-LayerWorldSmoke'}elseif($Stage -eq 'CombinedTest'){'-CombinedDemoSmoke'}else{'-RTSControlsSmoke'}),'-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes')}
 $args+=@('-unattended',"-abslog=$root\Evidence\Logs\$kind-runtime.log")
 $process=Start-Process -FilePath $exe -ArgumentList $args -WindowStyle Hidden -Wait -PassThru
 if($process.ExitCode -ne 0){throw "$kind runtime failed: $($process.ExitCode)"}
 $saved="$root\Builds\$ArchiveName\Windows\PlasticFatigue\Saved"
 $result="$saved\$kind.json"
 if((Get-Item -LiteralPath $result).LastWriteTimeUtc -lt $started){throw 'Stale game test result'}
 $data=Get-Content -LiteralPath $result -Raw | ConvertFrom-Json
 if(-not $data.passed){throw "$kind assertions failed"}
 if($Stage -in @('ReconTest','RecoveryTest','FieldRecoveryTest') -and (Select-String -LiteralPath "Evidence/Logs/$kind-runtime.log" -Pattern 'Check .* FAIL' -Quiet)){throw 'Recon test logged a failed assertion'}
 Copy-Item -LiteralPath $result -Destination "Evidence/Tests/$kind-runtime.json"
 if($Stage -in @('ControlsTest','CombinedTest','WorldTest','BuildingTest','BaseTest','WorkshopTest','AssemblyTest','WeaponsTest','ElevatorTest','SalvageTest','TechnologyTest','FactionModelsTest','ReconTest','RecoveryTest','FieldRecoveryTest')){
  New-Item -ItemType Directory -Force "Evidence/Runs/$kind" | Out-Null
  $names=if($Stage -eq 'FieldRecoveryTest'){@('field_01_ejected','field_02_equipped','field_03_missile','field_04_hit')}elseif($Stage -eq 'RecoveryTest'){@('recovery_01_picked_up','recovery_02_foreign_refit','recovery_03_research','recovery_04_manufactured','recovery_05_discovered','recovery_06_stays_revealed')}elseif($Stage -eq 'ReconTest'){@('recon_01_fog','recon_02_revealed','recon_03_lost','recon_04_scout','recon_05_underground_shroud','recon_06_assembled','recon_07_underground_revealed','recon_08_underground_fog')}elseif($Stage -eq 'FactionModelsTest'){@('factions_01_lineup','factions_02_rimtech','factions_03_milagro','factions_04_neuropa','factions_05_strategic','factions_06_exploded','factions_07_detached','factions_08_combat')}elseif($Stage -eq 'TechnologyTest'){@('technology_01_AIL_building','technology_02_AIL_active','technology_03_enhancers_owned','technology_04_boosted_combat')}elseif($Stage -eq 'SalvageTest'){@('salvage_01_severed','salvage_02_carried','salvage_03_equipped','salvage_04_firing')}elseif($Stage -eq 'ElevatorTest'){@('elevator_01_building','elevator_02_transit','elevator_03_underground','elevator_04_returned')}elseif($Stage -eq 'WeaponsTest'){@('weapons_01_energy','weapons_02_homing','weapons_03_gatling')}elseif($Stage -eq 'AssemblyTest'){@('assembly_01_configured','assembly_02_produced','assembly_03_combat')}elseif($Stage -eq 'WorkshopTest'){@('workshop_01_manufactured','workshop_02_carried','workshop_03_research','workshop_04_reproduced')}elseif($Stage -eq 'BaseTest'){@('base_01_construction','base_02_harvest','base_03_factory_queue','base_04_produced','base_05_hangar_repair')}elseif($Stage -eq 'BuildingTest'){@('building_01_site','building_02_complete','building_03_demolition','building_04_attack','building_05_destroyed','building_damage_25','building_damage_50','building_damage_75','building_build_25','building_build_50','building_build_75','building_06_fading','building_07_cleared')}elseif($Stage -eq 'WorldTest'){@('world_01_excavated','world_02_orbit','world_03_surface')}elseif($Stage -eq 'CombinedTest'){@('combined_01_city','combined_02_combat','combined_03_assembly','combined_04_severed','combined_05_route')}else{@('rts_surface','rts_underground','rts_orbit','rts_close')}
  foreach($name in $names){
   $capture=Get-Item -LiteralPath "$saved\GameCaptures\$name.png"
   if($capture.LastWriteTimeUtc -lt $started){throw "Stale capture $name"}
   Copy-Item -LiteralPath $capture.FullName -Destination "Evidence/Runs/$kind"
  }
  if($Stage -eq 'FactionModelsTest'){
   foreach($pattern in @('factions_walk_*.png','factions_strike_*.png')){
    $frames=Get-ChildItem -Path "$saved/GameCaptures/$pattern" | Where-Object {$_.LastWriteTimeUtc -ge $started}
    if($frames.Count -lt 3){throw "Missing fresh motion frames: $pattern"}
    foreach($frame in $frames){Copy-Item -LiteralPath $frame.FullName -Destination "Evidence/Runs/$kind"}
   }
  }
  foreach($bad in @('Fatal error:','LogMaterial: Error:','Invalid material [','Failed to find object','Failed to compile Material')){
   if(Select-String -LiteralPath "Evidence/Logs/$kind-runtime.log" -SimpleMatch $bad -Quiet){throw "Renderer/startup error: $bad"}
  }
 }
 $data | ConvertTo-Json
}
if($Stage -eq 'DataTest'){
 $started=[DateTime]::UtcNow
 $exe="$root\Builds\$ArchiveName\Windows\PlasticFatigue\Binaries\Win64\PlasticFatigue.exe"
 $process=Start-Process -FilePath $exe -ArgumentList @('-ValidateNativeData','-nullrhi','-nosound','-unattended',"-abslog=$root\Evidence\Logs\game-data-runtime.log") -WindowStyle Hidden -Wait -PassThru
 if($process.ExitCode -ne 0){throw "Native game-data runtime failed: $($process.ExitCode)"}
 $result="$root\Builds\$ArchiveName\Windows\PlasticFatigue\Saved\native-game-data.json"
 if((Get-Item -LiteralPath $result).LastWriteTimeUtc -lt $started){throw 'Stale game-data runtime result'}
 $data=Get-Content -LiteralPath $result -Raw | ConvertFrom-Json
 if(-not $data.passed -or -not $data.construction_passed -or $data.records -ne 411 -or $data.native_types -ne 202){throw 'Native game-data assertions failed'}
 if(-not(Select-String -LiteralPath Evidence/Logs/game-data-runtime.log -SimpleMatch 'NativeGameDataValidation PASS' -Quiet)){throw 'Missing native-data runtime pass marker'}
 Copy-Item -LiteralPath $result -Destination Evidence/Tests/native-game-runtime.json
 $data | ConvertTo-Json
}
