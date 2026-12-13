$ErrorActionPreference = 'Stop'
[void][Reflection.Assembly]::LoadFile((Resolve-Path "$PSScriptRoot\out\CopyTo100.exe").Path)
$folder = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString("N"))
[void][IO.Directory]::CreateDirectory($folder)
$src = Join-Path $folder 'save_999.sav'
$bytes = New-Object byte[] 348112
$bytes[0] = 2
[IO.File]::WriteAllBytes($src,$bytes)
$old = Join-Path $folder 'save_99.sav'
[IO.File]::WriteAllText($old,'keep')
if ([CopyTo100]::Publish($src,$folder) -ne 99) { throw 'Slot selection failed' }
if ([CopyTo100]::Publish($src,$folder) -ne 99) { throw 'Duplicate detection failed' }
if ((Get-FileHash $src).Hash -ne (Get-FileHash (Join-Path $folder 'save_98.sav')).Hash) { throw 'Data mismatch' }
if ([IO.File]::ReadAllText($old) -ne 'keep') { throw 'Overwrite' }
for ($i=0; $i -lt 98; ++$i) {
    [IO.File]::WriteAllText((Join-Path $folder ('save_{0:00}.sav' -f $i)),'keep')
}
$bytes[99] = 1
[IO.File]::WriteAllBytes($src,$bytes)
$blocked=$false
try { [CopyTo100]::Publish($src,$folder) } catch [IO.IOException] { $blocked=$true }
if (!$blocked) { throw 'Full directory was not rejected' }
[IO.File]::WriteAllText($src,'truncated')
$blocked=$false
try { [CopyTo100]::Publish($src,$folder) } catch [IO.IOException] { $blocked=$true }
if (!$blocked) { throw 'Truncated save was not rejected' }
"PASS: no overwrite, identical copy, duplicate detection, full folder and invalid input. Synthetic data: $folder"
