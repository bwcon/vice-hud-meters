# Makes dist\HudMeters-VERSION.zip. Run it after build.cmd.
param([Parameter(Mandatory)][string]$Version)
$ErrorActionPreference = 'Stop'
$stage = Join-Path $PSScriptRoot "dist\HudMeters-$Version"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $stage 'HudMeters\docs\media') | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'build\HudMeters.asi') $stage
# The manifest tells ViceHook's update check this version. Its version must be the one of this release.
$manifest = Join-Path $PSScriptRoot 'HudMeters.manifest.ini'
if ((Get-Content $manifest) -notcontains "version = $Version") { throw "HudMeters.manifest.ini: set version = $Version" }
Copy-Item $manifest $stage
foreach ($f in 'CHANGELOG.md', 'LICENSE', 'THIRD_PARTY.md') { Copy-Item (Join-Path $PSScriptRoot $f) (Join-Path $stage 'HudMeters') }
Copy-Item (Join-Path $PSScriptRoot 'docs\media\*.jpg') (Join-Path $stage 'HudMeters\docs\media')
Copy-Item (Join-Path $PSScriptRoot 'docs\media\how-to-read.png'), (Join-Path $PSScriptRoot 'docs\media\levels.png') (Join-Path $stage 'HudMeters\docs\media')
Remove-Item (Join-Path $stage 'HudMeters\docs\media\cover.jpg'), (Join-Path $stage 'HudMeters\docs\media\make-room.jpg')
# The same README without the animations: they would make the zip ten times larger.
$readme = [IO.File]::ReadAllText((Join-Path $PSScriptRoot 'README.md')) -replace '(?m)^!\[[^\]]*\]\(docs/media/(?:demo|slide)\.gif\)\r?\n\r?\n', ''
[IO.File]::WriteAllText((Join-Path $stage 'HudMeters\README.md'), $readme)
New-Item -ItemType Directory (Join-Path $stage 'HudMeters\tools') | Out-Null
Copy-Item (Join-Path $PSScriptRoot 'tools\get_icons.py') (Join-Path $stage 'HudMeters\tools')  # never build\icons: they are pictures of the game
Copy-Item (Join-Path $PSScriptRoot 'icons-default'), (Join-Path $PSScriptRoot 'fonts') (Join-Path $stage 'HudMeters') -Recurse
Copy-Item (Join-Path $PSScriptRoot 'docs\SCORES.md') (Join-Path $stage 'HudMeters\docs')
Copy-Item (Join-Path $PSScriptRoot 'docs\LICENSE-*.txt') (Join-Path $stage 'HudMeters\docs')
# Not Compress-Archive: PowerShell 5 writes \ in the paths, and Linux tools read them wrong.
Remove-Item "$stage.zip" -Force -ErrorAction SilentlyContinue
& "$env:SystemRoot\System32\tar.exe" -a -c -f "$stage.zip" -C $stage HudMeters.asi HudMeters.manifest.ini HudMeters
if ($LASTEXITCODE) { throw 'tar failed' }
Get-FileHash "$stage.zip" -Algorithm SHA256 | Format-List Path, Hash
