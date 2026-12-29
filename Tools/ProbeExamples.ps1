# Load one example and exactly one local plugin archive per otherwise empty project.
param(
    [Parameter(Mandatory=$true)][string]$Work,
    [string]$Engine="$HOME\Epic Games\UE_5.9\Engine",
    [string]$Assets="$(Split-Path -Parent $PSScriptRoot)\Content\ArcLaneExamples"
)
$ErrorActionPreference='Stop'
$src=Split-Path -Parent $PSScriptRoot
$Work=[IO.Path]::GetFullPath($Work)
$batch="$Work\ExampleProbes\$(Get-Date -Format yyyyMMdd-HHmmss-fff)"
New-Item -ItemType Directory -Path $batch | Out-Null
New-Item -ItemType Directory -Path "$Work\Temp","$Work\DDC" -Force | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
foreach ($name in "ArcSight","ArcEdge"){
    $folder="$batch\$name"
    $item=if($name -eq "ArcSight"){"BP_ArcSightCharacter"}else{"BP_ArcBlade"}
    $methods=if($name -eq "ArcSight"){"connect_view,disconnect_view"}else{"open_window,sample_window,close_window"}
    $example="$folder\Content\ArcLaneExamples"
    New-Item -ItemType Directory -Path $example | Out-Null
    Copy-Item -LiteralPath "$Assets\$item.uasset" -Destination $example
    Expand-Archive -LiteralPath "$src\$name-1.0-UE5.9-Win64.zip" -DestinationPath "$folder\Plugins"
    $project="$folder\Example.uproject"
    @{FileVersion=3;EngineAssociation="5.9";Plugins=@(
        @{Name=$name;Enabled=$true},
        @{Name="PythonScriptPlugin";Enabled=$true;TargetAllowList=@("Editor")}
    )} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $project -Encoding UTF8
    $log="$folder\Test.log"
    $script="$folder\validate.py"
@"
import unreal as u
bp = u.load_asset('/Game/ArcLaneExamples/$item')
assert bp and isinstance(bp,u.Blueprint)
u.BlueprintEditorLibrary.compile_blueprint(bp)
c = bp.generated_class()
assert c and c.get_name() == '$($item)_C'
obj = u.get_default_object(c)
methods = '$methods'.split(',')
for m in methods:
    assert callable(getattr(obj,m,None)), (m,dir(obj))
u.log('ARCKIT_PORTABLE $name ' + c.get_name()+' '+','.join(methods))
"@ | Set-Content -LiteralPath $script -Encoding UTF8
    & "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project -run=pythonscript "-script=$script" -NullRHI '-DDC=(Local)' "-LocalDataCachePath=$Work\DDC" -NoZenAutoLaunch -NoSplash -NoAnalytics -NoLiveCoding -NoP4 -unattended -NoSound -NoCrashDialog "-abslog=$log" *> "$folder\Output.log"
    if ($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $log -Pattern 'ARCKIT_PORTABLE' -Quiet) -or (Select-String -LiteralPath $log -Pattern ': Error:|Failed to load /Script/Arc' -Quiet)){
        Select-String -LiteralPath $log -Pattern ': Error:|Failed to load /Script/Arc' | Select-Object -First 10 | ForEach-Object Line
        throw "Probe failed. See $log"
    }
    Select-String -LiteralPath $log -Pattern 'ARCKIT_PORTABLE' | ForEach-Object Line
}
Write-Output "Probes saved in $batch"
