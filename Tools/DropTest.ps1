# Unpack only the bundle into a new project, place the examples and exercise the cooked instances.
param(
    [Parameter(Mandatory=$true)][string]$Work,
    [string]$Engine="$HOME\Epic Games\UE_5.9\Engine",
    [string]$Bundle="$(Split-Path -Parent $PSScriptRoot)\ArcLane-UE59-Blueprints-Win64.zip",
    [switch]$EditorOnly
)
$ErrorActionPreference="Stop"
$Work=[IO.Path]::GetFullPath($Work)
$src=Split-Path -Parent $PSScriptRoot
$batch="$Work\Drop\$(Get-Date -Format yyyyMMdd-HHmmss-fff)"
$lab="$batch\Drop"
$project="$lab\ArcDrop.uproject"
$editor="$Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
if(!(Test-Path -LiteralPath $editor) -or !(Test-Path -LiteralPath $Bundle)){throw "Missing UE editor or bundle"}
if(Test-Path "$Work\SDK\HostWin64"){$env:UE_SDKS_ROOT="$Work\SDK"}
New-Item -ItemType Directory -Path $batch | Out-Null
New-Item -ItemType Directory -Path "$lab\Config","$Work\Temp","$Work\DDC" -Force | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
[Environment]::SetEnvironmentVariable("UE-LocalDataCachePath","$Work\DDC")
Expand-Archive -LiteralPath $Bundle -DestinationPath $lab
(Get-FileHash -LiteralPath $Bundle -Algorithm SHA256).Hash | Set-Content "$lab\.arcdrop" -Encoding ascii
if(Test-Path "$lab\Source"){throw "Bundle must not contain game code"}
@{FileVersion=3;EngineAssociation="5.9";Plugins=@(
    @{Name="ArcSight";Enabled=$true},
    @{Name="ArcEdge";Enabled=$true},
    @{Name="EnhancedInput";Enabled=$true},
    @{Name="PythonScriptPlugin";Enabled=$true;TargetAllowList=@("Editor")}
)} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $project -Encoding UTF8
# A blank UE 5.9 game uses Enhanced Input. These are scratch-project settings only.
Copy-Item -LiteralPath "$src\Config\DefaultInput.ini" -Destination "$lab\Config"
# Reuse the renderer/platform settings to keep derived data compatible with the lab.
$ini=Get-Content -LiteralPath "$src\Config\DefaultEngine.ini" -Raw
$ini=$ini.Replace('/Engine/Maps/Entry','/Game/Probe').Replace('GlobalDefaultGameMode=/Script/ArcLane.ArcLaneMode','')
if($ini -match '/Script/ArcLane'){throw "Unexpected game reference"}
Set-Content "$lab\Config\DefaultEngine.ini" $ini -Encoding utf8NoBOM
@"
[/Script/UnrealEd.ProjectPackagingSettings]
+MapsToCook=(FilePath="/Game/Probe")
bSkipEditorContent=True
bUseZenStore=False
bUseIoStore=True
InternationalizationPreset=English
bIncludeCrashReporter=False
"@ | Set-Content "$lab\Config\DefaultGame.ini" -Encoding utf8NoBOM
$common=@('-NullRHI','-NoSplash','-NoAnalytics','-NoLiveCoding','-NoP4','-unattended','-NoSound','-NoCrashDialog','-NoSteam')
$extra=@('-DDC=(Local)',"-LocalDataCachePath=$Work\DDC",'-NoZenAutoLaunch')
$maplog="$batch\Map.log"
Copy-Item -LiteralPath "$PSScriptRoot\drop_map.py" -Destination $batch
Write-Output "Blank project at $lab"
& $editor $project -run=pythonscript "-script=$batch\drop_map.py" @common @extra "-abslog=$maplog" *> "$batch\MapOut.log"
if($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $maplog -Pattern 'ARCDROP_READY' -Quiet)){
    Get-Content "$batch\MapOut.log" -Tail 18
    throw "Probe level creation failed. See $maplog"
}
$subject=[regex]::Match((Get-Content -LiteralPath $maplog -Raw),'ARCDROP_CAPSULE (/Game/Probe\.[^\s]+)').Groups[1].Value
if(!$subject){throw "Missing capsule path"}
$commands=@(
    'ke BP_ArcSightCharacter_C DisconnectView',
    'ke BP_ArcSightCharacter_C ConnectView false',
    'DEFER DEFER getall ArcSightComponent FollowView',
    "ke BP_ArcBlade_C OpenWindow ($subject) false",
    'getall ArcEdgeComponent bActive',
    "ke BP_ArcBlade_C SampleWindow ($subject) 0.016 ()",
    'getall ArcEdgeComponent LastStep',
    "ke BP_ArcBlade_C SampleWindow ($subject) 0.016 ()",
    'getall ArcEdgeComponent LastStep',
    'ke BP_ArcBlade_C CloseWindow',
    'getall ArcEdgeComponent bActive'
)
function Test-ArcDropInstances([string]$Phase,[string]$Exe,[array]$Leading){
    $log="$batch\$Phase.log"
    $options=$Leading+$common+@('-benchmark','-benchmarkseconds=1','-fps=60','-NoVSync',"-abslog=$log",("-ExecCmds="+($commands -join ',')))
    $cli=@($options | ForEach-Object {if($_ -match '\s'){'"'+$_+'"'}else{$_}})
    $p=Start-Process -FilePath $Exe -ArgumentList $cli -WindowStyle Hidden -Wait -PassThru
    if($p.ExitCode -ne 0){throw "Process failed. See $log"}
    Select-String -LiteralPath $log -Pattern 'PersistentLevel\.BP_Arc|Called .+ instance' | Where-Object Line -NotMatch 'Cmd:|Command Line:' | ForEach-Object Line
    $data=Get-Content -LiteralPath $log -Raw
    if($data -match ': Error:|Ensure condition failed|Failed to load /Script/Arc' -or
       ([regex]::Matches($data,"Called '.+' on 1 instance\(s\) of class '/Game/ArcLaneExamples/.+' \(1 succeeded\)")).Count -ne 6 -or
       $data -notmatch 'PersistentLevel\.BP_ArcSightCharacter[^\r\n]+Distance=430[^\r\n]+bUnsafe=False' -or
       $data -notmatch '(?s)BP_ArcBlade_C_\d+\.Edge\.bActive = True.+?BP_ArcBlade_C_\d+\.Edge\.bActive = False' -or
       $data -notmatch 'PersistentLevel\.BP_ArcBlade[^\r\n]+Tested=1' -or
       $data -notmatch 'PersistentLevel\.BP_ArcBlade[^\r\n]+Tested=0'){
        throw "Unexpected instance data. See $log"
    }
    Write-Output "ARCDROP_PASS $Phase"
}
Test-ArcDropInstances Editor $editor (@($project,'-game')+$extra)
if($EditorOnly){exit 0}
# A blank host needs both generated targets, including the editor receipt used by the cooker.
# Multi-target UAT nests UbtArgs under the game target. WaitMutex belongs to the outer UBT.
$env:UBT_EXTRA_ARGS="$env:UBT_EXTRA_ARGS -WaitMutex -MaxParallelActions=3 -NoUBA -NoUBALocal -NoXGE".Trim()
& "$Engine\Build\BatchFiles\RunUAT.bat" -WaitForUATMutex BuildCookRun "-project=$project" -platform=Win64 -clientconfig=Development -build -cook -stage -pak -package -map=/Game/Probe -archive "-archivedirectory=$batch\Pack" -nop4 -unattended -utf8output -nodebuginfo '-additionalcookeroptions=-SkipZenStore -NoZenAutoLaunch -DDC=(Local)' *> "$batch\Cook.log"
if($LASTEXITCODE -ne 0){
    Get-Content "$batch\Cook.log" -Tail 22
    throw "Packaging failed"
}
if(!(Test-Path "$batch\Pack\Windows\ArcDrop\Binaries\Win64\ArcDrop.exe")){
    throw "A stock UnrealGame binary was staged. Check plugin opt-in and the generated game target."
}
Test-ArcDropInstances Packaged "$batch\Pack\Windows\ArcDrop.exe" @()
Write-Output "Verified project in $batch"
