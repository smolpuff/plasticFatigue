# Newly authored research tool. RUN ONLY INSIDE the designated Windows VM.
param([Parameter(Mandatory)][string]$OriginalRoot,[Parameter(Mandatory)][string]$ReportPath)
$ErrorActionPreference='Stop'
$bios=Get-ItemProperty -LiteralPath 'HKLM:\HARDWARE\DESCRIPTION\System\BIOS'
if($bios.SystemProductName -notmatch 'VirtualBox'){throw 'Guest-only tool: VirtualBox machine identity required'}
$base=(Resolve-Path -LiteralPath $OriginalRoot).Path.TrimEnd('\')
$out=[IO.Path]::GetFullPath($ReportPath)
if($out.StartsWith($base+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Reports must be outside the original installation'}
if([IO.Path]::GetExtension($out) -ne '.json'){throw 'Only JSON metadata reports are allowed'}
function Get-InventoryFiles([string]$Directory){
 $d=Get-Item -LiteralPath $Directory -Force
 if($d.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Reparse directories are not inspected'}
 foreach($entry in Get-ChildItem -LiteralPath $Directory -Force){
  if($entry.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Reparse entries are not inspected'}
  if($entry.PSIsContainer){Get-InventoryFiles $entry.FullName}else{$entry}
 }
}
$files=@(Get-InventoryFiles $base | Sort-Object FullName | ForEach-Object {
 [ordered]@{relative_path=$_.FullName.Substring($base.Length+1).Replace('\','/');bytes=$_.Length;sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()}
})
$report=[ordered]@{schema='mf.file-inventory.v1';collected_utc=[DateTime]::UtcNow.ToString('o');vm_product='VirtualBox';files=$files}
# No original bytes, archive entries, resources, executable or absolute source path.
$parent=[IO.DirectoryInfo]::new([IO.Path]::GetDirectoryName($out))
while($parent){
 if(-not $parent.Exists -or $parent.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Report directory must exist and have no reparse parents'}
 $parent=$parent.Parent
}
$bytes=[Text.UTF8Encoding]::new($false).GetBytes(($report | ConvertTo-Json -Depth 5))
$handle=[IO.File]::Open($out,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
try{$handle.Write($bytes,0,$bytes.Length)}finally{$handle.Dispose()}
Write-Output "Metadata only: $($files.Count) file paths, byte counts and SHA256 hashes. No original program executed."
