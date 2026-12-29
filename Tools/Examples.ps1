# Build the separate Editor-only authoring tool and test the saved, portable Blueprints.
param(
    [Parameter(Mandatory=$true)][string]$Work,
    [ValidateSet("Build","Generate","Check","Stress","All")][string]$Mode="All",
    [string]$Engine="$HOME\Epic Games\UE_5.9\Engine",
    [switch]$SourcePlugins
)
$ErrorActionPreference="Stop"
$src=Split-Path -Parent $PSScriptRoot
$Work=[IO.Path]::GetFullPath($Work)
if (Test-Path "$Work\SDK\HostWin64"){$env:UE_SDKS_ROOT="$Work\SDK"}
$folder=if($SourcePlugins){"KitSrc"}else{"Kit"}
$lab="$Work\$folder"
$project="$lab\ArcKit.uproject"
if(!(Test-Path "$lab\.arckit") -and (Test-Path $lab)){throw "Choose a dedicated Work location."}
New-Item -ItemType Directory -Path $lab,"$lab\Content","$lab\Plugins","$Work\DDC","$Work\Temp" -Force | Out-Null
New-Item -ItemType File -Path "$lab\.arckit" -Force | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
[Environment]::SetEnvironmentVariable("UE-LocalDataCachePath","$Work\DDC")
if ($Mode -in "All","Build"){
    Copy-Item -LiteralPath "$PSScriptRoot\ArcKit\ArcKit.uproject" -Destination $lab
    & robocopy "$PSScriptRoot\ArcKit\Source" "$lab\Source" /E /XD Binaries Intermediate Saved /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8){throw "Kit sync failed"}
    foreach($name in 'ArcSight','ArcEdge'){
        if ($SourcePlugins) {
            & robocopy "$src\Plugins\$name" "$lab\Plugins\$name" /E /XD Binaries Intermediate Saved /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
            if ($LASTEXITCODE -ge 8){throw "Plugin sync failed"}
        } else {
            $zip="$src\$name-1.0-UE5.9-Win64.zip"
            if(!(Test-Path $zip)){throw "Missing $zip. Alternatively use -SourcePlugins."}
            $stamp="$lab\$name.sha256"
            $digest=(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
            if(!(Test-Path $stamp) -or (Get-Content -LiteralPath $stamp) -ne $digest -or !(Test-Path "$lab\Plugins\$name\$name.uplugin")){
                Expand-Archive -LiteralPath $zip -DestinationPath "$lab\Plugins" -Force
                $digest | Set-Content -LiteralPath $stamp -Encoding ascii
            }
        }
    }
    & "$Engine\Build\BatchFiles\Build.bat" ArcKitEditor Win64 Development "-Project=$project" "-Log=$lab\BuildKit.log" -WaitMutex -NoUBA -NoUBALocal -NoHotReload -NoHotReloadFromIDE -NoXGE -MaxParallelActions=3
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
}
foreach($op in 'Generate','Check','Stress'){
    if($Mode -notin 'All',$op){continue}
    $log="$lab\$op.log"
    $params=@($project,"-run=ArcExamples","-Lane$op",'-NullRHI','-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch','-NoSplash','-NoAnalytics','-NoLiveCoding','-NoP4','-unattended','-NoSound','-NoCrashDialog',"-abslog=$log")
    & "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" @params *> "$lab\$op-output.log"
    if ($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $log -Pattern "ARCKIT_OK $op" -Quiet)){
        Get-Content "$lab\$op-output.log" -Tail 18
        throw "$op failed. See $log"
    }
    Select-String -LiteralPath $log -Pattern 'ARCKIT_' | ForEach-Object Line
}
