[CmdletBinding()]
param(
   [Parameter(Mandatory=$true)][string]$Exe,
   [Parameter(Mandatory=$true)][string]$QtDir,
   [Parameter(Mandatory=$true)][string]$Out
)
$ErrorActionPreference = 'Stop'
$Exe = (Resolve-Path $Exe).Path
$QtDir = (Resolve-Path $QtDir).Path
$Out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)
if (Test-Path $Out) { throw 'Choose a new release staging folder.' }
$deploy = Join-Path $QtDir 'bin/windeployqt.exe'
if (!(Test-Path $deploy -PathType Leaf)) { throw "windeployqt not found: $deploy" }
New-Item $Out -ItemType Directory | Out-Null
$destinationExe = Join-Path $Out 'TrainingDiary.exe'
Copy-Item $Exe $destinationExe
& $deploy --release --no-translations --compiler-runtime --dir $Out $destinationExe
if ($LASTEXITCODE -ne 0) { throw "windeployqt exited with code $LASTEXITCODE" }
@('platforms/qwindows.dll', 'platforms/qoffscreen.dll', 'sqldrivers/qsqlite.dll') | ForEach-Object {
    $fromSDK = Join-Path $QtDir ("plugins/" + $_)
    $toPackage = Join-Path $Out $_
    if (!(Test-Path $fromSDK -PathType Leaf)) { throw "Required Qt plug-in missing: $_" }
    New-Item (Split-Path $toPackage -Parent) -ItemType Directory -Force | Out-Null
    Copy-Item $fromSDK $toPackage -Force
}
$tlsPlugin = Join-Path $QtDir 'plugins/tls/qschannelbackend.dll'
if (Test-Path $tlsPlugin -PathType Leaf) {
    New-Item (Join-Path $Out 'tls') -ItemType Directory -Force | Out-Null
    Copy-Item $tlsPlugin (Join-Path $Out 'tls/qschannelbackend.dll') -Force
}
Set-Content (Join-Path $Out 'qt.conf') "[Paths]`nPrefix=.`nPlugins=." -Encoding ascii
@('Qt6Core.dll', 'Qt6Gui.dll', 'Qt6Widgets.dll', 'Qt6Sql.dll', 'Qt6Network.dll',
  'platforms/qwindows.dll', 'platforms/qoffscreen.dll', 'sqldrivers/qsqlite.dll') | ForEach-Object {
    if (!(Test-Path (Join-Path $Out $_) -PathType Leaf)) { throw "Package incomplete: $_" }
}
@"
TrainingDiary uses Qt runtime libraries.
Qt sources and licenses: https://code.qt.io/cgit/qt/qtbase.git/
Qt open-source licensing overview: https://www.qt.io/licensing/open-source-lgpl-obligations
Use Microsoft's official x64 VC++ Redistributable if your Windows does not yet have the appropriate runtime.
"@ | Set-Content (Join-Path $Out 'THIRD-PARTY-NOTICES.txt') -Encoding utf8
Get-ChildItem $Out -Recurse -File | Select-Object Name, Length
