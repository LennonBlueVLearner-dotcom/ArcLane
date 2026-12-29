# Package a runtime plugin with Epic's BuildPlugin, then load it in a new no-code host.
param(
    [Parameter(Mandatory=$true)][string]$Work,
    [Parameter(Mandatory=$true)][ValidateSet("ArcSight","ArcEdge")][string]$Name,
    [string]$Engine="$HOME\Epic Games\UE_5.9\Engine"
)
$ErrorActionPreference="Stop"
$src=Split-Path -Parent $PSScriptRoot
$Work=[IO.Path]::GetFullPath($Work)
if (Test-Path "$Work\SDK\HostWin64"){$env:UE_SDKS_ROOT="$Work\SDK"}
# BuildPlugin has its own lock. Let its child UBT processes wait for concurrent builds too.
$env:UBT_EXTRA_ARGS="$env:UBT_EXTRA_ARGS -WaitMutex -MaxParallelActions=3 -NoUBA -NoUBALocal -NoXGE".Trim()
$batch="$Work\PluginBuilds\$Name-$(Get-Date -Format yyyyMMdd-HHmmss-fff)"
$inputDir="$batch\SourceOnly\$Name"
$hostDir="$batch\Host"
$pkg="$hostDir\Plugins\$Name"
New-Item -ItemType Directory -Path $batch | Out-Null
New-Item -ItemType Directory -Path $inputDir,"$hostDir\Content","$Work\Temp","$Work\DDC" -Force | Out-Null
$env:TEMP="$Work\Temp"
$env:TMP=$env:TEMP
Copy-Item -LiteralPath "$src\Plugins\$Name\$Name.uplugin" -Destination $inputDir
Copy-Item -LiteralPath "$src\Plugins\$Name\Source" -Destination $inputDir -Recurse
if(Test-Path $pkg){throw "BuildPlugin requires a new package path."}
& "$Engine\Build\BatchFiles\RunUAT.bat" -WaitForUATMutex BuildPlugin "-Plugin=$inputDir\$Name.uplugin" "-Package=$pkg" -StrictIncludes -TargetPlatforms=Win64 -nop4 -unattended -utf8output *> "$batch\BuildPlugin.log"
if ($LASTEXITCODE -ne 0){
    Get-Content "$batch\BuildPlugin.log" -Tail 24
    throw "BuildPlugin failed for $Name"
}
$project="$hostDir\CheckPlugin.uproject"
@{FileVersion=3;EngineAssociation="5.9";Plugins=@(
    @{Name=$Name;Enabled=$true},
    @{Name="PythonScriptPlugin";Enabled=$true;TargetAllowList=@("Editor")}
)} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $project -Encoding UTF8
$prop=if ($Name -eq "ArcSight") {"arm_length"} else {"blade_radius"}
$value=if ($Name -eq "ArcSight") {430} else {3}
@"
import unreal as ue
kind = ue.load_class(None, '/Script/$Name.$($Name)Component')
assert kind
value = ue.get_default_object(kind).get_editor_property('$prop')
assert abs(value-$value)<.001
ue.log('ARCLANE_PLUGIN_OK $Name ' + str(value))
"@ | Set-Content -LiteralPath "$batch\probe.py" -Encoding UTF8
& "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $project -run=pythonscript "-script=$batch\probe.py" -NullRHI '-DDC=(Local)' "-LocalDataCachePath=$Work\DDC" -NoZenAutoLaunch -NoSplash -NoAnalytics -NoLiveCoding -NoP4 -unattended -NoSound -NoCrashDialog "-abslog=$batch\Probe.log" *> "$batch\Probe-output.log"
if($LASTEXITCODE -ne 0 -or !(Select-String -Path "$batch\Probe.log" -Pattern "ARCLANE_PLUGIN_OK $Name " -Quiet)){throw "Load test failed in $batch\Probe.log"}
if(!(Test-Path "$pkg\Binaries\Win64\UnrealEditor-$Name.dll")){throw "Missing editor module"}
Write-Output "ARCLANE_BINARY_OK $pkg"
Get-Content "$batch\BuildPlugin.log" | Select-String 'BUILD SUCCESSFUL|Result:|Building plugin for target platforms' | ForEach-Object Line
