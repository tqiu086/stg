# Run a verification scenario headless and print its checks.
#   powershell -File tools/run_scenario.ps1 -Scenario B [-Seed 7] [-Extra "-StgNoBackground"]
# Screenshots: Saved/StgShots/. Full log: Saved/StgShots/scenario_<name>.log
param(
    [Parameter(Mandatory = $true)][string]$Scenario,
    [int]$Seed = 7,
    [string]$Extra = ""
)
$root = Split-Path -Parent $PSScriptRoot
$editor = "D:\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
$logDir = Join-Path $root "Saved\StgShots"
New-Item -ItemType Directory -Force $logDir | Out-Null
$log = Join-Path $logDir "scenario_$Scenario.log"
$argList = @("`"$root\stg.uproject`"", "/Game/Maps/L_Battle", "-game", "-RenderOffscreen", "-ResX=1920", "-ResY=1080", "-windowed", "-ForceRes",
          "-benchmark", "-fps=60", "-nosound", "-unattended", "-nosplash", "-StgSeed=$Seed", "-StgScenario=$Scenario", "-stdout", "-FullStdOutLogOutput")
if ($Extra) { $argList += $Extra.Split(" ") }
$p = Start-Process -FilePath $editor -ArgumentList $argList -RedirectStandardOutput $log -NoNewWindow -Wait -PassThru
Select-String -Path $log -Pattern "SCN:|LogStgSpec: Error|LogStgGame" | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]', '' }
"exit code $($p.ExitCode)"
