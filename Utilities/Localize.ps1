# The game's texts in every language (LOC-02): gather, translate, compile.
#   powershell -File Utilities/Localize.ps1            gather the texts, fill the Russian file from Utilities/Localization, compile
#   powershell -File Utilities/Localize.ps1 -Gather    only gather (new texts appear in Content/Localization/Game/ru/Game.po)
# The editor must be closed. Gathering rewrites Game.po, so the translations live elsewhere: Utilities/Localization/GameText_ru.json
# (interface), Afterform_GameData_Rus (Return Tree, HEROES) and Afterform_Glossary (names). A text left untranslated stays English.
# FillTranslations.py reads the Excel books: the Python it runs on needs openpyxl (pip install openpyxl), or pass -Python <path>.
param([switch]$Gather, [string]$Python = 'python')
# The Unreal project lies next to this folder, in "Unreal Editor". Logs are named, not given by path: the engine puts
# them into Saved\Logs itself, and a path with a space in it would be cut at the space.
$Project = Join-Path (Split-Path -Parent $PSScriptRoot) 'Unreal Editor'
$Editor = 'D:\Programs\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Uproject = Join-Path $Project 'Afterform.uproject'
if (-not $Gather) {
    & $Python -c "import openpyxl" 2>$null
    if ($LASTEXITCODE -ne 0) { "No openpyxl in $Python : run 'pip install openpyxl' or pass -Python"; exit 1 }
}

function Run-Step($Config, $Log) {
    & $Editor $Uproject -run=GatherText "-config=$Config" -unattended -nullrhi -nosplash -NoSound -nop4 "-log=$(Split-Path -Leaf $Log)" | Out-Null
    $Errors = Select-String -Path $Log -Pattern 'LogGatherText.*Error|LogLocalization.*Error|Commandlet->Main return this error code: [1-9]' | Select-Object -First 8
    "$Config exit $LASTEXITCODE"
    $Errors | ForEach-Object { $_.Line.Substring(0, [Math]::Min(220, $_.Line.Length)) }
}

# Texts in assets need a localization key before they can be gathered (Utilities/KeyAssetTexts.py).
& $Editor $Uproject -run=pythonscript "-script=$(Join-Path $PSScriptRoot 'KeyAssetTexts.py')" -unattended -nullrhi -nosplash -NoSound -nop4 -log=Localize_Keys.log | Out-Null
Select-String -Path (Join-Path $Project 'Saved\Logs\Localize_Keys.log') -Pattern 'KeyAssetTexts:' | ForEach-Object { $_.Line }
Run-Step 'Config/Localization/Game_Gather.ini' (Join-Path $Project 'Saved\Logs\Localize_Gather.log')
if ($Gather) { return }
& $Python -X utf8 (Join-Path $PSScriptRoot 'FillTranslations.py')
Run-Step 'Config/Localization/Game_Compile.ini' (Join-Path $Project 'Saved\Logs\Localize_Compile.log')
Get-ChildItem (Join-Path $Project 'Content\Localization\Game') -Recurse -Filter *.locres | ForEach-Object { "$($_.Directory.Name)/$($_.Name) $($_.Length)" }
