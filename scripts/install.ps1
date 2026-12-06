# Installs the freshly built ModMenu.asi and its own menu file into the game's plugins folder.
# Keeps your existing ModMenu.ini.
param(
    [string]$Game = "F:\SteamLibrary\steamapps\common\Assassins Creed Odyssey"
)
$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot -Parent
$built = Join-Path $root "build\Release\ModMenu.asi"
if (-not (Test-Path $built)) { throw "No build found at $built. Build first." }
if (-not (Test-Path (Join-Path $Game "ACOdyssey.exe"))) { throw "ACOdyssey.exe not found in $Game" }
if (Get-Process ACOdyssey -ErrorAction SilentlyContinue) { throw "The game is running. Close it first." }

$plugins = Join-Path $Game "plugins"
$menus = New-Item -ItemType Directory -Force (Join-Path $plugins "ModMenu")
Copy-Item $built (Join-Path $plugins "ModMenu.asi") -Force
Copy-Item (Join-Path $root "data\ModMenu\Mod Menu.ini") $menus -Force
Write-Host "Installed: $plugins\ModMenu.asi and $menus\Mod Menu.ini"
if (Test-Path (Join-Path $plugins "ModMenu.ini")) { Write-Host "Kept your ModMenu.ini" }
Write-Host "After playing, the log is at: $plugins\ModMenu.log"
