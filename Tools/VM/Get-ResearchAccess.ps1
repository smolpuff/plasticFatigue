param(
 [string]$VMName='Marbles Windows 11 Clean Test',
 [string]$VBoxManage='C:\Program Files\Oracle\VirtualBox\VBoxManage.exe'
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
# Hypervisor metadata only. Never mount a disk, start a guest, change isolation,
# enumerate host game files or execute a downloaded/original program.
$raw=& $VBoxManage showvminfo $VMName --machinereadable
if($LASTEXITCODE -ne 0){throw 'Unable to query the selected VM'}
$settings=@{};$shares=0
foreach($line in $raw){
 if($line -match '^([^=]+)="(.*)"$'){
  $key=$Matches[1];$value=$Matches[2]
  if($key -match '^(VMState|ostype|clipboard|draganddrop|nic[1-8]|cableconnected[1-8])$'){$settings[$key]=$value}
  if($key -match '^SharedFolderName'){$shares++}
 }
}
$ga=& $VBoxManage guestproperty get $VMName /VirtualBox/GuestAdd/Version
$guestPropertyExit=$LASTEXITCODE
$blocks=[Collections.Generic.List[string]]::new()
if($guestPropertyExit -ne 0){$blocks.Add("Guest-property query failed with VirtualBox exit code $guestPropertyExit; no Guest Additions version verified")}
if($settings.VMState -ne 'running'){$blocks.Add('Guest is not running; guest execution not tested')}
if($settings.clipboard -ne 'disabled'){$blocks.Add('Clipboard is enabled; source work must not rely on this channel')}
if($settings.draganddrop -ne 'disabled'){$blocks.Add('Drag-and-drop is enabled; source work must not rely on this channel')}
if($shares -gt 0){$blocks.Add('Shared folders exist; review isolation before original payload handling')}
if($settings.nic1 -ne 'none' -and $settings.cableconnected1 -ne 'off'){$blocks.Add('Guest networking is configured and not verified disconnected; review before original execution')}
$blocks.Add('Authenticated guest execution has not been established; native installation is reported present but not freshly verified by this query')
$report=[ordered]@{schema='mf.research-access.v1';observed_utc=[DateTime]::UtcNow.ToString('o');vm_name=$VMName;settings=$settings;shared_folder_count=$shares;guest_additions_property=($ga -join ' ');guest_execution_verified=$false;original_build_verified=$false;blockers=$blocks;actions='Read-only hypervisor metadata queries only; no VM configuration changes'}
$dest=Join-Path $root 'Evidence\VM';New-Item -ItemType Directory -Force $dest | Out-Null
$report | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $dest 'access-state.json') -Encoding utf8
$report | ConvertTo-Json -Depth 5
