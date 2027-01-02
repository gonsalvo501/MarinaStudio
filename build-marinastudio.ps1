<#
.SYNOPSIS
    Configura, compila e instala MarinaStudio.exe en Windows usando Clang 18 + Ninja + dependencias precompiladas.
#>
param(
    [switch]$ConfigureOnly,
    [switch]$SkipConfigure
)

$ErrorActionPreference = "Stop"

$SrcDir     = "C:\Proyectos\MarinaStudio"
$BuildDir   = "C:\Proyectos\MarinaStudio-build"
$DepsDir    = "C:\Proyectos\MarinaStudio-env\_install"
$InstallDir = "C:\Proyectos\MarinaStudio-install"
$Toolchain  = "C:\Proyectos\toolchain\llvm-mingw-20240619-ucrt-x86_64\bin"

# Prepend Clang 18 + prebuilt deps + bundled Python to PATH
$env:PATH = "$Toolchain;$DepsDir\bin;$DepsDir\lib;$DepsDir\python;$DepsDir\python\Scripts;$env:PATH"
$env:CMAKE_PREFIX_PATH = $DepsDir
$env:PKG_CONFIG_PATH = "$DepsDir\lib\pkgconfig;$DepsDir\share\pkgconfig"
$env:PYTHONPATH = "$DepsDir\lib\site-packages;$DepsDir\python\Lib\site-packages"
$env:XDG_DATA_DIRS = "$DepsDir\share"

if (-not $SkipConfigure) {
    Write-Host "=== [1/2] Configurando MarinaStudio con CMake + Ninja ===" -ForegroundColor Cyan
    New-Item -ItemType Directory -Path $BuildDir -Force | Out-Null
    cmake -S $SrcDir -B $BuildDir -G Ninja `
        -DCMAKE_BUILD_TYPE=Release `
        -DCMAKE_C_COMPILER="$Toolchain\clang.exe" `
        -DCMAKE_CXX_COMPILER="$Toolchain\clang++.exe" `
        -DCMAKE_PREFIX_PATH="$DepsDir" `
        -DCMAKE_INSTALL_PREFIX="$InstallDir" `
        -DBUILD_TESTING=OFF `
        -DHIDE_SAFE_ASSERTS=OFF `
        -DCMAKE_DISABLE_FIND_PACKAGE_KSeExpr=ON `
        -DPython_ROOT_DIR="$DepsDir\python" `
        -DPython_EXECUTABLE="$DepsDir\python\python.exe"
    if ($LASTEXITCODE -ne 0) {
        throw "Error en CMake configure (exit code $LASTEXITCODE)"
    }
}

if ($ConfigureOnly) {
    Write-Host "Configuración completada." -ForegroundColor Green
    exit 0
}

Write-Host "=== [2/2] Compilando e instalando MarinaStudio.exe ===" -ForegroundColor Cyan
cmake --build $BuildDir --target install -j $env:NUMBER_OF_PROCESSORS
if ($LASTEXITCODE -ne 0) {
    throw "Error compilando MarinaStudio (exit code $LASTEXITCODE)"
}

Write-Host ""
Write-Host "=== MarinaStudio compilado correctamente ===" -ForegroundColor Green
Write-Host "Ejecutable: $InstallDir\bin\MarinaStudio.exe"

# Actualizar accesos directos (Escritorio, Menú Inicio y barra de tareas si ya está anclado)
$exePath = "$InstallDir\bin\MarinaStudio.exe"
$icoPath = "$InstallDir\bin\marinastudio.ico"
$m3dSrc  = "$PSScriptRoot\tools\mannequin_cc0.m3d"
if (Test-Path $m3dSrc) { Copy-Item $m3dSrc "$InstallDir\bin\mannequin_cc0.m3d" -Force }
$wbSrc   = "$PSScriptRoot\tools\webcam_pose_bridge.py"
if (Test-Path $wbSrc) {
    New-Item -ItemType Directory -Path "$InstallDir\bin\tools" -Force | Out-Null
    Copy-Item $wbSrc "$InstallDir\bin\tools\webcam_pose_bridge.py" -Force
}
$ws = New-Object -ComObject WScript.Shell
$desktopLnk = Join-Path ([Environment]::GetFolderPath("Desktop")) "Marina Studio.lnk"
$startMenuLnk = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\Marina Studio.lnk"
$taskbarDir = Join-Path $env:APPDATA "Microsoft\Internet Explorer\Quick Launch\User Pinned\TaskBar"

function Update-MarinaShortcut([string]$lnkPath) {
    $sc = $ws.CreateShortcut($lnkPath)
    $sc.TargetPath = $exePath
    $sc.WorkingDirectory = "$InstallDir\bin"
    if (Test-Path $icoPath) { $sc.IconLocation = "$icoPath,0" }
    $sc.Description = "Marina Studio"
    $sc.Save()
}

Update-MarinaShortcut $desktopLnk
Update-MarinaShortcut $startMenuLnk

# Si ya hay un acceso directo de Marina Studio anclado en la barra de tareas, actualizarlo in-place
if (Test-Path $taskbarDir) {
    $pinned = Get-ChildItem $taskbarDir -Filter "*Marina*.lnk" -ErrorAction SilentlyContinue
    foreach ($p in $pinned) {
        Update-MarinaShortcut $p.FullName
        Write-Host "Acceso directo anclado actualizado: $($p.FullName)" -ForegroundColor Cyan
    }
}
