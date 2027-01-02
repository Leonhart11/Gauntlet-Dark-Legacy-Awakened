# Builds the release zip: dist\GauntletDL-Awakened-v<port\version.txt>-windows-x64.zip
# It holds the launcher, the setup and the finished game program, which holds nothing of the disc (check_exe.py makes sure): the
# setup copies the disc's files out of the player's own disc image, so the game folder must never be shared. The program has the
# match list's address and access key in it (build_pc.py, lobby_header), which is why the source code is not in the zip.
#
# usage: powershell -ExecutionPolicy Bypass -File port\tools\package.ps1 -Llvm <llvm-mingw folder> [-Out <folder>] [-Python <python.exe>]
# Beside the zip goes <name>-map.txt: what the numbers in a player's gdl_error.txt mean. Keep it, don't publish it.
param(
    [Parameter(Mandatory = $true)][string]$Llvm,
    [string]$Out,
    [string]$Python = 'python',
    [switch]$Rehearse                          # a package for trying out: also takes a -test version. Never publish one
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $Out) { $Out = "$repo\dist" }
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Out = (Resolve-Path -LiteralPath $Out).Path
$version = (Get-Content -LiteralPath "$repo\port\version.txt" -Raw).Trim()
if ($version -match '-test$' -and -not $Rehearse) { throw "port\version.txt is $version, for the test copy only. Set the release's version first." }
# Launchers up to 1.0.0-beta7 look only for GauntletDL-Native, so 1.0.0 and 1.0.1 kept it;
# launchers from 1.0.0 on also take GauntletDL-Awakened (launcher/setup/update.ps1 and update.py).
$base = 'GauntletDL-Awakened'                  # the same in package_linux.py and package_mac.py
$name = "$base-v$version-windows-x64"
$stage = "$Out\$name"; $zip = "$Out\$name.zip"
if ((Test-Path -LiteralPath $stage) -or (Test-Path -LiteralPath $zip)) { throw "$stage (or its .zip) already exists. Delete or rename it, or change port\version.txt." }

# Copies named files or patterns only, so nothing unexpected gets in.
function Put([string]$from, [string]$to, [string[]]$only) {
    New-Item -ItemType Directory -Force -Path "$stage\$to" | Out-Null
    foreach ($p in $only) {
        $f = @(Get-ChildItem -Path "$from\$p" -File)
        if (-not $f.Count) { throw "nothing matches $from\$p" }
        $f | Copy-Item -Destination "$stage\$to"
    }
}

# the game: the same program as in build\pc, without the names of its functions
& $Python "$repo\port\build_pc.py" --need-lobby --toolchain $Llvm
if ($LASTEXITCODE -ne 0) { throw 'game build failed' }
New-Item -ItemType Directory -Force -Path "$stage\program" | Out-Null
& "$Llvm\bin\x86_64-w64-mingw32-strip.exe" -o "$stage\program\GauntletDL.exe" "$repo\build\pc\gauntlet_dl.exe"
if ($LASTEXITCODE -ne 0) { throw 'strip failed' }
Copy-Item -LiteralPath "$repo\port\assets\prompts.png" -Destination "$stage\program\prompts.png"
Copy-Item -LiteralPath "$repo\port\version.txt" -Destination "$stage\program\version.txt"
Copy-Item -LiteralPath "$repo\build\pc\gauntlet_dl.map" -Destination "$Out\$name-map.txt"

# the launcher
New-Item -ItemType Directory -Force -Path $stage | Out-Null
Push-Location "$repo\launcher"
try {
    & "$Llvm\bin\x86_64-w64-mingw32-windres.exe" src\gauntlet.rc -O coff -o "$Out\gauntlet_res.o"
    if ($LASTEXITCODE -ne 0) { throw 'launcher resources failed' }
    $pages = Get-ChildItem src\ui*.c | ForEach-Object { "src\$($_.Name)" }    # a new page's file is picked up by itself
    & "$Llvm\bin\x86_64-w64-mingw32-clang.exe" -O2 -s -std=gnu11 -municode -mwindows -D_WIN32_WINNT=0x0A00 "-DLAUNCHER_VERSION=\`"$version\`"" `
        -o "$stage\GauntletLauncher.exe" src\gfx.c src\ini.c src\games.c src\darklegacy.c src\controls.c ..\port\host\padart.c src\hdpack.c src\saves.c src\music.c $pages src\plat_win32.c "$Out\gauntlet_res.o" `
        -lshell32 -lcomdlg32 -lole32 -luuid -lgdi32 -luser32 -lwinhttp -lwinmm -static
    if ($LASTEXITCODE -ne 0) { throw 'launcher build failed' }
} finally { Pop-Location; Remove-Item -LiteralPath "$Out\gauntlet_res.o" -ErrorAction SilentlyContinue }
Put "$repo\launcher\fonts" 'fonts' '*.ttf', '*-LICENSE.txt'
Put "$repo\launcher\setup" 'setup' 'setup.ps1', 'update.ps1', 'gc_extract.py'
Put "$repo\launcher\setup" '.' 'Setup.cmd'
Put "$repo\port\release" '.' 'README.txt', 'THIRD-PARTY.txt'
Copy-Item -LiteralPath "$repo\LICENSE" -Destination "$stage\LICENSE.txt"            # CC0: the decompilation
Copy-Item -LiteralPath "$repo\LICENSE-MIT" -Destination "$stage\LICENSE-MIT.txt"    # the PC port
Put "$Llvm\x86_64-w64-mingw32\share\mingw32" 'licenses' 'COPYING.MinGW-w64-runtime.txt'
Copy-Item -LiteralPath "$Llvm\LICENSE.TXT" -Destination "$stage\licenses\LLVM-LICENSE.txt"

# nothing from the game, no picture packs (HQ art and the rooms of Graphics > Scene are downloads of their own), no settings, logs or saves, no program but the game and the launcher, nothing naming this PC
$ok = '.py', '.ps1', '.cmd', '.txt', '.ttf'
$bad = Get-ChildItem -LiteralPath $stage -Recurse -File -Force | Where-Object {
    -not ($_.Extension -in $ok -or $_.Name -eq 'GauntletLauncher.exe' -or $_.FullName -in "$stage\program\GauntletDL.exe", "$stage\program\prompts.png") }
if ($bad) { throw "must not be in a release: $($bad.FullName -join ', ')" }
& $Python "$repo\port\tools\check_exe.py" "$stage\program\GauntletDL.exe" "$stage\GauntletLauncher.exe"
if ($LASTEXITCODE -ne 0) { throw 'a program holds something that must not be in a release' }
foreach ($f in Get-ChildItem -LiteralPath $stage -Recurse -File) {
    $t = [Text.Encoding]::GetEncoding(28591).GetString([IO.File]::ReadAllBytes($f.FullName)).Replace("`0", '')
    foreach ($w in ":\Users\", $repo, $env:USERNAME, $env:COMPUTERNAME) {
        if ($t.IndexOf($w, [StringComparison]::OrdinalIgnoreCase) -ge 0) { throw "$($f.FullName) names this PC: $w" }
    }
}

& "$env:SystemRoot\System32\tar.exe" -a -c -f $zip -C $Out $name
if ($LASTEXITCODE -ne 0) { throw 'could not make the zip' }
Get-Item -LiteralPath $zip | Select-Object Name, Length
(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLower()
