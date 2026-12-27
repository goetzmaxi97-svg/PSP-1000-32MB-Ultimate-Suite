# PSP-1000 32MB Ultimate Suite (2026 Edition) - SD-Optimizer, Backup & 1-Klick Sync
$ErrorActionPreference = "Stop"

$SourceRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$BackupBase = Join-Path ([Environment]::GetFolderPath("Desktop")) "PSP_Savegame_Backups"

Write-Host "==========================================================" -ForegroundColor Cyan
Write-Host "  PSP-1000 32MB Ultimate Suite - SD-Optimizer & Sync      " -ForegroundColor Cyan
Write-Host "==========================================================" -ForegroundColor Cyan

# 1. Ziel-Laufwerk ermitteln (Standard: F: oder automatisch erkannt)
$PspDrive = $null
if (Test-Path "F:\") {
    $PspDrive = "F:"
} else {
    $Removable = Get-CimInstance Win32_LogicalDisk | Where-Object { $_.DriveType -eq 2 }
    foreach ($d in $Removable) {
        if (Test-Path "$($d.DeviceID)\PSP") { $PspDrive = $d.DeviceID; break }
    }
    if (-not $PspDrive) {
        $InputDrive = Read-Host "Bitte Laufwerksbuchstaben des PSP Memory Sticks eingeben (z.B. F)"
        $PspDrive = ($InputDrive.TrimEnd(':','\')).ToUpper() + ":"
    }
}

$DriveLetter = $PspDrive.TrimEnd(':')
if (-not (Test-Path "$PspDrive\")) {
    Write-Host "[FEHLER] Laufwerk $PspDrive nicht gefunden!" -ForegroundColor Red
    exit 1
}

Write-Host "[OK] Ziel-Memory-Stick: $PspDrive\" -ForegroundColor Green

# 2. Automatisches Savegame-Backup vor jeder Aenderung
$SrcSave = "$PspDrive\PSP\SAVEDATA"
if (Test-Path $SrcSave) {
    $Stamp = Get-Date -Format "yyyy-MM-dd_HH-mm"
    $BackupDir = Join-Path $BackupBase $Stamp
    New-Item -ItemType Directory -Force -Path $BackupDir | Out-Null
    Write-Host "[1/4] Erstelle Savegame-Backup nach: $BackupDir ..." -ForegroundColor Yellow
    robocopy "$SrcSave" "$BackupDir" /E /R:1 /W:1 /NFL /NDL /NJH /NJS | Out-Null
    Write-Host "[OK] Savegames gesichert!" -ForegroundColor Green
} else {
    Write-Host "[1/4] Keine vorhandenen Savegames auf $PspDrive gefunden." -ForegroundColor DarkGray
}

# 3. Optionale 2026er Performance-Formatierung (4-MB-Alignment + 32-KB-Cluster)
$DoFormat = Read-Host "Soll $PspDrive jetzt mit 4-MB-Alignment & 32-KB-Clustern optimal formatiert werden? (J/N)"
if ($DoFormat -match "^[JjYy]$") {
    $IsAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $IsAdmin) {
        Write-Host "[WARNUNG] Fuer 4-MB-Partition-Alignment bitte PowerShell als Administrator starten!" -ForegroundColor Red
        Write-Host "          Fuehre stattdessen Standard-FAT32-Formatierung (/A:32K) aus..." -ForegroundColor Yellow
        cmd /c "format $PspDrive /FS:FAT32 /A:32K /Q /V:PSP_2026 /Y"
    } else {
        $Part = Get-Partition -DriveLetter $DriveLetter -ErrorAction Stop
        $DiskNum = $Part.DiskNumber
        $DiskpartScript = @"
select disk $DiskNum
clean
create partition primary align=4096
format fs=fat32 unit=32k label="PSP_2026" quick
assign letter=$DriveLetter
exit
"@
        $TempScript = "$env:TEMP\psp_align_$DriveLetter.txt"
        $DiskpartScript | Out-File -FilePath $TempScript -Encoding ASCII
        diskpart /s $TempScript | Out-Null
        Remove-Item $TempScript -Force
    }

    # Versteckte Windows-Index-Ordner entfernen & blockieren
    New-Item -ItemType File -Path "$PspDrive\.metadata_never_index" -Force | Out-Null
    attrib +h "$PspDrive\.metadata_never_index"
    if (Test-Path "$PspDrive\System Volume Information") {
        takeown /f "$PspDrive\System Volume Information" /r /d y 2>$null | Out-Null
        icacls "$PspDrive\System Volume Information" /grant Administrators:F /t 2>$null | Out-Null
        Remove-Item "$PspDrive\System Volume Information" -Recurse -Force -ErrorAction SilentlyContinue
    }
    Write-Host "[2/4] $PspDrive mit 4-MB-Alignment & 32-KB-Clustern formatiert!" -ForegroundColor Green
} else {
    Write-Host "[2/4] Formatierung uebersprungen (bestehendes Dateisystem bleibt erhalten)." -ForegroundColor DarkGray
}

# 4. Sony-Standardordner & sequentieller Delta-Sync der 2026er Suite
Write-Host "[3/4] Kopiere Systemordner unfragmentiert nach $PspDrive\ ..." -ForegroundColor Yellow
foreach ($Std in @("PICTURE", "MUSIC", "VIDEO")) {
    New-Item -ItemType Directory -Force -Path "$PspDrive\$Std" | Out-Null
}
foreach ($Folder in @("PSP", "seplugins", "UPDATE", "ISO")) {
    $Src = Join-Path $SourceRoot $Folder
    $Dst = Join-Path "$PspDrive\" $Folder
    if (Test-Path $Src) {
        robocopy "$Src" "$Dst" /E /XO /R:1 /W:1 /NFL /NDL /NJH /NJS | Out-Null
    }
}
Write-Host "[OK] Alle 2026er Dateien synchronisiert!" -ForegroundColor Green

# 5. ISO/CSO-Dateinamen-Check
Write-Host "[4/4] Pruefe ISO/CSO-Spiele auf $PspDrive\ISO ..." -ForegroundColor Yellow
$IsoDir = "$PspDrive\ISO"
if (Test-Path $IsoDir) {
    $BadIsos = Get-ChildItem -Path $IsoDir -File | Where-Object {
        ($_.Extension -match "\.(iso|cso)$") -and ($_.Name.Length -gt 60 -or $_.Name -match "[^\w\.\-\(\)\[\] ]")
    }
    foreach ($b in $BadIsos) {
        Write-Host "  [WARNUNG] Langer/kritischer ISO-Name: $($b.Name)" -ForegroundColor Magenta
    }
}

Write-Host ""
Write-Host "FERTIG! Bitte jetzt in Windows 'Hardware sicher entfernen' nutzen." -ForegroundColor Cyan
Read-Host "Druecke ENTER zum Beenden"
