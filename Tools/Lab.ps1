param(
    [ValidateSet("Build","Play","Material","Test","Shots","Record","Package","PackTest","PackShots","PackRecord","Mobile","GameBuild","Blueprints")]
    [string]$Mode="Play",
    [string]$Engine=$env:UE59_ENGINE,
    [string]$Work=(Split-Path -Parent $PSScriptRoot),
    [int]$Width=1440,[int]$Height=810,
    [string]$Extra="",[switch]$Native,[switch]$SkipRebuild
)
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
if (!$Engine) {
    $Engine=@("$HOME\Epic Games\UE_5.9\Engine","$env:ProgramFiles\Epic Games\UE_5.9\Engine") |
        Where-Object {Test-Path "$_\Binaries\Win64\UnrealEditor-Cmd.exe"} | Select-Object -First 1
}
if(!$Engine){throw "Specify -Engine <path to UE_5.9\Engine>"}
$Work=[IO.Path]::GetFullPath($Work)
$lab=$src
if($Work -ne $src) {
    $lab="$Work\Lab"
    if(Test-Path "$Work\SDK\HostWin64"){$env:UE_SDKS_ROOT="$Work\SDK"}
    New-Item -ItemType Directory -Path $lab,"$Work\Temp" -Force | Out-Null
    $env:TEMP="$Work\Temp"
    $env:TMP=$env:TEMP
    foreach($d in 'Source','Plugins','Content','Config','Tools'){
        if(Test-Path "$src\$d"){
            & robocopy "$src\$d" "$lab\$d" /E /XD Binaries Intermediate Saved __pycache__ /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
            if ($LASTEXITCODE -ge 8){throw "Sync failed for $d"}
        }
    }
    Copy-Item "$src\ArcLane.uproject" "$lab\ArcLane.uproject" -Force
} else {$Work="$src\.work"}
New-Item -ItemType Directory -Path "$Work\DDC" -Force | Out-Null
$env:UE_LocalDataCachePath="$Work\DDC"
[Environment]::SetEnvironmentVariable("UE-LocalDataCachePath","$Work\DDC")
$project="$lab\ArcLane.uproject"
if($Mode -in 'Build','GameBuild'){
    $target=if($Mode -eq 'Build'){'ArcLaneEditor'}else{'ArcLane'}
    & "$Engine\Build\BatchFiles\Build.bat" $target Win64 Development "-Project=$project" "-Log=$Work\UBT-$target.log" -WaitMutex -NoUBA -NoUBALocal -NoHotReload -NoHotReloadFromIDE -NoXGE -MaxParallelActions=4
    exit $LASTEXITCODE
}
if ($Mode -eq "Package"){
    # Wait for any other builds on this machine. Keep the staged sources fixed across both targets.
    if($SkipRebuild -and (!(Test-Path "$lab\Binaries\Win64\ArcLane.exe") -or !(Test-Path "$lab\Binaries\Win64\UnrealEditor-ArcLane.dll"))){throw "Build Development game and editor before using -SkipRebuild."}
    foreach($target in 'ArcLaneEditor','ArcLane'){
        if($SkipRebuild){break}
        & "$Engine\Build\BatchFiles\Build.bat" $target Win64 Development "-Project=$project" "-Log=$Work\UBT-$target.log" -WaitMutex -NoUBA -NoUBALocal -NoHotReload -NoHotReloadFromIDE -NoXGE -MaxParallelActions=3
        if ($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    }
    & "$Engine\Build\BatchFiles\RunUAT.bat" -WaitForUATMutex BuildCookRun "-project=$project" -platform=Win64 -clientconfig=Development -skipbuild -nocompileeditor -cook -stage -pak -package -map=/Engine/Maps/Entry -archive "-archivedirectory=$Work\Pack" -nop4 -unattended -utf8output -nodebuginfo '-additionalcookeroptions=-SkipZenStore -NoZenAutoLaunch -DDC=(Local)' '-UbtArgs=-NoUBA -NoUBALocal -NoXGE -MaxParallelActions=4'
    exit $LASTEXITCODE
}
$exe="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$params=@($project,'-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch','-NoLiveCoding','-NoP4','-NoAssetRegistryCache','-NoSaveLayout','-NoEpicPortal','-NoSteam')
if ($Mode -like "Pack*"){$exe="$Work\Pack\Windows\ArcLane\Binaries\Win64\ArcLane.exe";$params=@()}
$log="$Work\$Mode.log"
$params+=@('-d3d11','-NoSplash','-NoSound','-NoAnalytics','-NoCrashDialog',"-abslog=$log")
if($Mode -eq 'Blueprints'){
    $params=@($params | Where-Object {$_ -ne '-d3d11'})
    & $exe @params -run=CompileAllBlueprints '-AllowListFile=Tools/Blueprints.txt' -NullRHI -unattended
    if($LASTEXITCODE -ne 0){throw "Blueprint compilation failed. See $log"}
    foreach($asset in 'BP_ArcSightCharacter','BP_ArcBlade'){
        if(!(Select-String -LiteralPath $log -SimpleMatch -Pattern "/Game/ArcLaneExamples/$asset.$asset" -Quiet)){
            throw "Missing $asset in $log"
        }
    }
    exit 0
}
if($Mode -eq 'Material'){
    & $exe @params -run=pythonscript "-script=$lab\Tools\material.py" -AllowCommandletRendering -RenderOffscreen -unattended
    if($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $log -SimpleMatch 'ARCLANE_MATERIAL_READY' -Quiet)){throw "Check $log"}
    if($src -ne $lab){
        New-Item -ItemType Directory -Path "$src\Content\ArcLane" -Force | Out-Null
        Copy-Item "$lab\Content\ArcLane\M_Ink.uasset" "$src\Content\ArcLane\" -Force
    }
    exit 0
}
$params+=@('-game','-windowed','-ForceRes',"-ResX=$Width","-ResY=$Height",'-NoScreenMessages','-NoVSync')
if($Extra){$params+=@($Extra.Split(" ",[StringSplitOptions]::RemoveEmptyEntries))}
if($Native){$params+='-LaneNative'}
if($Mode -eq 'Play'){
    & $exe @params '-ExecCmds=t.MaxFPS 90'
    exit $LASTEXITCODE
}
$params+=@('-unattended','-RenderOffscreen','-benchmark','-fps=60')
if ($Mode -eq 'Mobile'){$params+='-FeatureLevelES31'}
if ($Mode -like '*Test'){$params=@($params | Where-Object {$_ -ne '-d3d11'})+@('-NullRHI','-LaneTest')}
elseif ($Mode -like '*Record'){$params+='-LaneRecord'}
else{$params+='-LaneShots'}
if ($Mode -like "Pack*") {
    # The packaged game is a GUI process. Wait for capture and shutdown before reading its log.
    $argList=@($params | ForEach-Object { if ($_ -match '\s') { '"'+$_+'"' } else { $_ } })
    $p=Start-Process -FilePath $exe -ArgumentList $argList -WindowStyle Hidden -Wait -PassThru
    $code=$p.ExitCode
} else {
    & $exe @params
    $code=$LASTEXITCODE
}
if($code -ne 0 -or !(Select-String -LiteralPath $log -SimpleMatch 'ARCLANE_DONE' -Quiet)){throw "Run failed ($code). See $log"}
Select-String -LiteralPath $log -Pattern 'ARCLANE_' | ForEach-Object { $_.Line }
