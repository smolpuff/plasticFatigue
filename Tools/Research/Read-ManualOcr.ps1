# Windows PowerShell 5.1 WinRT OCR; user-provided scanned manual only.
param([Parameter(Mandatory)][string]$ImageDirectory,[Parameter(Mandatory)][string]$OutputPath)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null=[Windows.Storage.StorageFile,Windows.Storage,ContentType=WindowsRuntime]
$null=[Windows.Graphics.Imaging.BitmapDecoder,Windows.Foundation,ContentType=WindowsRuntime]
$null=[Windows.Media.Ocr.OcrEngine,Windows.Foundation,ContentType=WindowsRuntime]
$null=[Windows.Globalization.Language,Windows.Globalization,ContentType=WindowsRuntime]
$taskMethod=[System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {$_.Name -eq 'AsTask' -and $_.IsGenericMethod -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'} | Select-Object -First 1
function Await-WinRT($Operation,[Type]$ResultType){
 $t=$taskMethod.MakeGenericMethod($ResultType).Invoke($null,@($Operation));$t.Wait();return $t.Result
}
$engine=[Windows.Media.Ocr.OcrEngine]::TryCreateFromLanguage([Windows.Globalization.Language]::new('en-US'))
if(-not $engine){throw 'English Windows OCR language is unavailable'}
$rows=@()
foreach($p in Get-ChildItem -LiteralPath $ImageDirectory -Filter 'page-*.png' | Sort-Object Name){
 $file=Await-WinRT ([Windows.Storage.StorageFile]::GetFileFromPathAsync($p.FullName)) ([Windows.Storage.StorageFile])
 $stream=Await-WinRT ($file.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
 $decoder=Await-WinRT ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($stream)) ([Windows.Graphics.Imaging.BitmapDecoder])
 $bitmap=Await-WinRT ($decoder.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
 $result=Await-WinRT ($engine.RecognizeAsync($bitmap)) ([Windows.Media.Ocr.OcrResult])
 $page=[int]([IO.Path]::GetFileNameWithoutExtension($p.Name).Substring(5))
 $rows+=@{pdf_page=$page;text=$result.Text;lines=@($result.Lines | ForEach-Object {$_.Text})}
 $bitmap.Dispose();$stream.Dispose()
}
@{schema='mf.manual-ocr.v1';source='metal_fatigue_manual.pdf';method='Windows OCR en-US on rendered scan; text is unverified until visually checked';pages=$rows} | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath $OutputPath -Encoding UTF8
Write-Output "OCR_COMPLETE pages=$($rows.Count)"
