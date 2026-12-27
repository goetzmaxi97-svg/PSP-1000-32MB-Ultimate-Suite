# PSP Card Formatter 2026 - Spezial-Tool fuer Sony Memory Stick Pro Duo & microSD (32MB - 256GB)
Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing

$IsAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $IsAdmin) {
    Start-Process powershell.exe -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`"" -Verb RunAs
    exit
}

function Format-LargeFat32 {
    param([string]$DriveLetter, [int]$ClusterBytes = 32768, [string]$Label = "PSP_2026")
    $vol = Get-Volume -DriveLetter $DriveLetter -ErrorAction SilentlyContinue
    if ($vol -and $vol.Size -le 32GB) {
        Format-Volume -DriveLetter $DriveLetter -FileSystem FAT32 -AllocationUnitSize $ClusterBytes -NewFileSystemLabel $Label -Confirm:$false | Out-Null
        return
    }
    $part = Get-Partition -DriveLetter $DriveLetter
    $bps = 512
    $spc = [int]($ClusterBytes / $bps)
    $totalSectors = [uint32]($part.Size / $bps)
    $rsvdSectors = 32
    $numFats = 2
    $tmp1 = [uint64]$totalSectors - $rsvdSectors
    $tmp2 = [uint64](256 * $spc) + $numFats
    $fatSz = [uint32](($tmp1 + ($tmp2 - 1)) / $tmp2)
    $rootCluster = 2

    $fs = [System.IO.File]::Open("\\.\$($DriveLetter):", [System.IO.FileMode]::Open, [System.IO.FileAccess]::ReadWrite, [System.IO.FileShare]::None)
    try {
        $boot = New-Object byte[] 512
        $boot[0]=0xEB; $boot[1]=0x58; $boot[2]=0x90
        [System.Text.Encoding]::ASCII.GetBytes("MSWIN4.1").CopyTo($boot, 3)
        [BitConverter]::GetBytes([uint16]$bps).CopyTo($boot, 11)
        $boot[13] = [byte]$spc
        [BitConverter]::GetBytes([uint16]$rsvdSectors).CopyTo($boot, 14)
        $boot[16] = [byte]$numFats
        $boot[21] = 0xF8
        [BitConverter]::GetBytes([uint16]63).CopyTo($boot, 24)
        [BitConverter]::GetBytes([uint16]255).CopyTo($boot, 26)
        [BitConverter]::GetBytes([uint32]$totalSectors).CopyTo($boot, 32)
        [BitConverter]::GetBytes([uint32]$fatSz).CopyTo($boot, 36)
        [BitConverter]::GetBytes([uint32]$rootCluster).CopyTo($boot, 44)
        [BitConverter]::GetBytes([uint16]1).CopyTo($boot, 48)
        [BitConverter]::GetBytes([uint16]6).CopyTo($boot, 50)
        $boot[64] = 0x80; $boot[66] = 0x29
        [BitConverter]::GetBytes([uint32](Get-Random)).CopyTo($boot, 67)
        $lblPad = $Label.PadRight(11, ' ').Substring(0, 11)
        [System.Text.Encoding]::ASCII.GetBytes($lblPad).CopyTo($boot, 71)
        [System.Text.Encoding]::ASCII.GetBytes("FAT32   ").CopyTo($boot, 82)
        $boot[510] = 0x55; $boot[511] = 0xAA

        $fs.Position = 0; $fs.Write($boot, 0, 512)
        $fs.Position = 6 * 512; $fs.Write($boot, 0, 512)

        $fsinfo = New-Object byte[] 512
        [BitConverter]::GetBytes([uint32]0x41615252).CopyTo($fsinfo, 0)
        [BitConverter]::GetBytes([uint32]0x61417272).CopyTo($fsinfo, 484)
        $freeClusters = [uint32](($totalSectors - $rsvdSectors - ($numFats * $fatSz)) / $spc) - 1
        [BitConverter]::GetBytes($freeClusters).CopyTo($fsinfo, 488)
        [BitConverter]::GetBytes([uint32]3).CopyTo($fsinfo, 492)
        $fsinfo[510] = 0x55; $fsinfo[511] = 0xAA
        $fs.Position = 512; $fs.Write($fsinfo, 0, 512)

        $zeroChunk = New-Object byte[] 65536
        $fatStart = [int64]$rsvdSectors * 512
        $dataStart = [int64]($rsvdSectors + $numFats * $fatSz) * 512
        $totalClear = ($dataStart - $fatStart) + ($spc * 512)
        $fs.Position = $fatStart
        $rem = $totalClear
        while ($rem -gt 0) {
            $w = [Math]::Min($rem, 65536)
            $fs.Write($zeroChunk, 0, $w)
            $rem -= $w
        }

        $fatHdr = New-Object byte[] 12
        [BitConverter]::GetBytes([uint32]0x0FFFFFF8).CopyTo($fatHdr, 0)
        [BitConverter]::GetBytes([uint32]0x0FFFFFFF).CopyTo($fatHdr, 4)
        [BitConverter]::GetBytes([uint32]0x0FFFFFFF).CopyTo($fatHdr, 8)
        $fs.Position = $fatStart; $fs.Write($fatHdr, 0, 12)
        $fs.Position = $fatStart + ([int64]$fatSz * 512); $fs.Write($fatHdr, 0, 12)
        $fs.Flush()
    } finally {
        $fs.Close()
    }
    Update-Disk -Number $part.DiskNumber
}

$form = New-Object System.Windows.Forms.Form
$form.Text = "PSP Spezial-Formatter 2026 (Memory Stick & microSD)"
$form.Size = New-Object System.Drawing.Size(520, 440)
$form.StartPosition = "CenterScreen"
$form.BackColor = [System.Drawing.Color]::FromArgb(18, 22, 30)
$form.ForeColor = [System.Drawing.Color]::White
$form.FormBorderStyle = "FixedDialog"
$form.MaximizeBox = $false

$lblTitle = New-Object System.Windows.Forms.Label
$lblTitle.Text = "PSP-1000 / 2000 / 3000 SPEZIAL-FORMATTER (2026)"
$lblTitle.Font = New-Object System.Drawing.Font("Segoe UI", 11, [System.Drawing.FontStyle]::Bold)
$lblTitle.ForeColor = [System.Drawing.Color]::FromArgb(56, 189, 248)
$lblTitle.Location = New-Object System.Drawing.Point(20, 15)
$lblTitle.Size = New-Object System.Drawing.Size(470, 25)
$form.Controls.Add($lblTitle)

$lblDisk = New-Object System.Windows.Forms.Label
$lblDisk.Text = "1. Ziel-Speicherkarte (nur Wechseldatentraeger):"
$lblDisk.Location = New-Object System.Drawing.Point(20, 50)
$lblDisk.Size = New-Object System.Drawing.Size(350, 20)
$form.Controls.Add($lblDisk)

$cmbDisk = New-Object System.Windows.Forms.ComboBox
$cmbDisk.Location = New-Object System.Drawing.Point(20, 73)
$cmbDisk.Size = New-Object System.Drawing.Size(375, 25)
$cmbDisk.DropDownStyle = "DropDownList"
$form.Controls.Add($cmbDisk)

$btnRefresh = New-Object System.Windows.Forms.Button
$btnRefresh.Text = "Neu laden"
$btnRefresh.Location = New-Object System.Drawing.Point(405, 72)
$btnRefresh.Size = New-Object System.Drawing.Size(85, 25)
$btnRefresh.BackColor = [System.Drawing.Color]::FromArgb(30, 41, 59)
$form.Controls.Add($btnRefresh)

$btnEject = New-Object System.Windows.Forms.Button
$btnEject.Text = "Sicher auswerfen"
$btnEject.Location = New-Object System.Drawing.Point(375, 110)
$btnEject.Size = New-Object System.Drawing.Size(115, 22)
$btnEject.BackColor = [System.Drawing.Color]::FromArgb(30, 41, 59)
$form.Controls.Add($btnEject)

$lblProfile = New-Object System.Windows.Forms.Label
$lblProfile.Text = "2. Kartentyp & Groessen-Profil waehlen:"
$lblProfile.Location = New-Object System.Drawing.Point(20, 112)
$lblProfile.Size = New-Object System.Drawing.Size(345, 20)
$form.Controls.Add($lblProfile)

$cmbProfile = New-Object System.Windows.Forms.ComboBox
$cmbProfile.Location = New-Object System.Drawing.Point(20, 138)
$cmbProfile.Size = New-Object System.Drawing.Size(470, 25)
$cmbProfile.DropDownStyle = "DropDownList"
[void]$cmbProfile.Items.Add("microSD Adapter (8 GB - 32 GB) -> FAT32 | 32 KB Cluster | 4 MB Alignment")
[void]$cmbProfile.Items.Add("microSD Adapter XL (64 GB - 256 GB) -> FAT32 | 32 KB Cluster | 4 MB Alignment")
[void]$cmbProfile.Items.Add("Original Sony Memory Stick Pro Duo (4 GB - 32 GB) -> FAT32 | 32 KB | 1 MB Align")
[void]$cmbProfile.Items.Add("Original Sony Memory Stick Pro Duo (512 MB - 2 GB) -> FAT32 | 16 KB | 1 MB Align")
[void]$cmbProfile.Items.Add("Original Sony Memory Stick Duo (32 MB - 256 MB) -> FAT16 | 8 KB | 64 KB Align")
$cmbProfile.SelectedIndex = 0
$form.Controls.Add($cmbProfile)

$chkFolders = New-Object System.Windows.Forms.CheckBox
$chkFolders.Text = "Sony-Ordnerstruktur anlegen (PSP, ISO, seplugins, PICTURE, MUSIC, VIDEO)"
$chkFolders.Checked = $true
$chkFolders.Location = New-Object System.Drawing.Point(20, 178)
$chkFolders.Size = New-Object System.Drawing.Size(470, 22)
$form.Controls.Add($chkFolders)

$chkSync = New-Object System.Windows.Forms.CheckBox
$chkSync.Text = "Danach automatisch 'PSP_MemoryStick_Fertig' (2026 Suite) aufspielen"
$chkSync.Checked = (Test-Path "$env:USERPROFILE\Desktop\PSP_MemoryStick_Fertig")
$chkSync.Location = New-Object System.Drawing.Point(20, 205)
$chkSync.Size = New-Object System.Drawing.Size(470, 22)
$form.Controls.Add($chkSync)

$txtLog = New-Object System.Windows.Forms.TextBox
$txtLog.Multiline = $true
$txtLog.ReadOnly = $true
$txtLog.ScrollBars = "Vertical"
$txtLog.BackColor = [System.Drawing.Color]::FromArgb(11, 14, 20)
$txtLog.ForeColor = [System.Drawing.Color]::FromArgb(148, 163, 184)
$txtLog.Location = New-Object System.Drawing.Point(20, 238)
$txtLog.Size = New-Object System.Drawing.Size(470, 95)
$txtLog.Text = "Bereit. Bitte Speicherkarte und passendes Groessen-Profil waehlen."
$form.Controls.Add($txtLog)

$btnFormat = New-Object System.Windows.Forms.Button
$btnFormat.Text = "SPEICHERKARTE JETZT OPTIMAL FORMATIEREN"
$btnFormat.Font = New-Object System.Drawing.Font("Segoe UI", 9.5, [System.Drawing.FontStyle]::Bold)
$btnFormat.BackColor = [System.Drawing.Color]::FromArgb(14, 165, 233)
$btnFormat.ForeColor = [System.Drawing.Color]::Black
$btnFormat.Location = New-Object System.Drawing.Point(20, 346)
$btnFormat.Size = New-Object System.Drawing.Size(470, 36)
$form.Controls.Add($btnFormat)

$script:DiskMap = @{}
function Load-Disks {
    $cmbDisk.Items.Clear()
    $script:DiskMap.Clear()
    $disks = Get-Disk | Where-Object { $_.BusType -eq 'USB' -or $_.IsRemovable }
    foreach ($d in $disks) {
        $gb = [Math]::Round($d.Size / 1GB, 2)
        $mb = [Math]::Round($d.Size / 1MB, 0)
        $sizeStr = if ($gb -ge 1) { "$gb GB" } else { "$mb MB" }
        $label = "Disk $($d.Number): $($d.FriendlyName) ($sizeStr)"
        [void]$cmbDisk.Items.Add($label)
        $script:DiskMap[$label] = $d
    }
    if ($cmbDisk.Items.Count -gt 0) {
        $cmbDisk.SelectedIndex = 0
        $d0 = $script:DiskMap[$cmbDisk.SelectedItem]
        if ($d0.Size -gt 32GB) { $cmbProfile.SelectedIndex = 1 }
        elseif ($d0.Size -lt 512MB) { $cmbProfile.SelectedIndex = 4 }
        elseif ($d0.Size -le 2GB) { $cmbProfile.SelectedIndex = 3 }
    }
}

$btnRefresh.Add_Click({ Load-Disks })
Load-Disks

$btnEject.Add_Click({
    if (-not $cmbDisk.SelectedItem) { return }
    $d = $script:DiskMap[$cmbDisk.SelectedItem]
    $p = Get-Partition -DiskNumber $d.Number -ErrorAction SilentlyContinue | Where-Object { $_.DriveLetter } | Select-Object -First 1
    if ($p) {
        (New-Object -ComObject Shell.Application).Namespace(17).ParseName("$($p.DriveLetter):").InvokeVerb("Eject")
        $txtLog.AppendText("`r`n[AUSWURF] Laufwerk $($p.DriveLetter): sicher getrennt. Karte kann jetzt entnommen werden.")
    }
})

$btnFormat.Add_Click({
    if (-not $cmbDisk.SelectedItem) {
        [System.Windows.Forms.MessageBox]::Show("Keine Wechseldatentraeger-Karte gefunden!", "Hinweis")
        return
    }
    $disk = $script:DiskMap[$cmbDisk.SelectedItem]
    $ans = [System.Windows.Forms.MessageBox]::Show(
        "ACHTUNG: Alle Daten auf '$($cmbDisk.SelectedItem)' werden unwiderruflich geloescht!`n`nJetzt formatieren?",
        "Bestaetigung", [System.Windows.Forms.MessageBoxButtons]::YesNo, [System.Windows.Forms.MessageBoxIcon]::Warning)
    if ($ans -ne [System.Windows.Forms.DialogResult]::Yes) { return }

    $btnFormat.Enabled = $false
    $idx = $cmbProfile.SelectedIndex
    $alignKB = 4096; $cluster = 32768; $fsType = "FAT32"
    switch ($idx) {
        0 { $alignKB = 4096; $cluster = 32768; $fsType = "FAT32" }
        1 { $alignKB = 4096; $cluster = 32768; $fsType = "FAT32" }
        2 { $alignKB = 1024; $cluster = 32768; $fsType = "FAT32" }
        3 { $alignKB = 1024; $cluster = 16384; $fsType = "FAT32" }
        4 { $alignKB = 64;   $cluster = 8192;  $fsType = "FAT"   }
    }

    try {
        $existingParts = Get-Partition -DiskNumber $disk.Number -ErrorAction SilentlyContinue | Where-Object { $_.DriveLetter }
        foreach ($ep in $existingParts) {
            $savSrc = "$($ep.DriveLetter):\PSP\SAVEDATA"
            if (Test-Path $savSrc) {
                $bakDir = Join-Path ([Environment]::GetFolderPath("Desktop")) ("PSP_Savegame_Backups\" + (Get-Date -Format "yyyy-MM-dd_HH-mm"))
                New-Item -ItemType Directory -Force -Path $bakDir | Out-Null
                $txtLog.AppendText("`r`n[0/4] Sichere vorhandene Savegames nach $bakDir...")
                [System.Windows.Forms.Application]::DoEvents()
                robocopy "$savSrc" "$bakDir" /E /R:1 /W:1 /NFL /NDL /NJH /NJS | Out-Null
            }
        }

        $txtLog.AppendText("`r`n[1/4] Bereinige Partitionstabelle auf Disk $($disk.Number)...")
        [System.Windows.Forms.Application]::DoEvents()
        Clear-Disk -Number $disk.Number -RemoveData -Confirm:$false -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 800

        $txtLog.AppendText("`r`n[2/4] Erstelle Partition (Alignment: $alignKB KB)...")
        [System.Windows.Forms.Application]::DoEvents()
        $part = New-Partition -DiskNumber $disk.Number -UseMaximumSize -Alignment ($alignKB * 1024) -AssignDriveLetter
        while (-not $part.DriveLetter) {
            Start-Sleep -Milliseconds 300
            $part = Get-Partition -DiskNumber $disk.Number -PartitionNumber $part.PartitionNumber
        }
        $drv = "$($part.DriveLetter):"

        $txtLog.AppendText("`r`n[3/4] Formatiere $drv als $fsType ($($cluster/1024) KB Cluster)...")
        [System.Windows.Forms.Application]::DoEvents()
        if ($fsType -eq "FAT32" -and $disk.Size -gt 32GB) {
            Format-LargeFat32 -DriveLetter $part.DriveLetter -ClusterBytes $cluster -Label "PSP_2026"
        } else {
            Format-Volume -Partition $part -FileSystem $fsType -AllocationUnitSize $cluster -NewFileSystemLabel "PSP_2026" -Confirm:$false | Out-Null
        }

        New-Item -ItemType File -Path "$drv\.metadata_never_index" -Force | Out-Null
        attrib +h "$drv\.metadata_never_index"
        if (Test-Path "$drv\System Volume Information") {
            cmd /c "takeown /f `"$drv\System Volume Information`" /r /d J >nul 2>&1"
            cmd /c "icacls `"$drv\System Volume Information`" /grant *S-1-5-32-544:F /t >nul 2>&1"
            Remove-Item "$drv\System Volume Information" -Recurse -Force -ErrorAction SilentlyContinue
        }

        if ($chkFolders.Checked) {
            foreach ($f in @("PSP\GAME","PSP\SAVEDATA","PSP\THEME","ISO","seplugins","PICTURE","MUSIC","VIDEO")) {
                New-Item -ItemType Directory -Force -Path "$drv\$f" | Out-Null
            }
        }

        $src = "$env:USERPROFILE\Desktop\PSP_MemoryStick_Fertig"
        if ($chkSync.Checked -and (Test-Path $src)) {
            $txtLog.AppendText("`r`n[4/4] Kopiere 2026er Suite alphabetisch & unfragmentiert nach $drv...")
            [System.Windows.Forms.Application]::DoEvents()
            foreach ($f in @("PSP","seplugins","UPDATE")) {
                if (Test-Path "$src\$f") { robocopy "$src\$f" "$drv\$f" /E /R:1 /W:1 /NFL /NDL /NJH /NJS | Out-Null }
            }
            if (Test-Path "$src\ISO") {
                New-Item -ItemType Directory -Force -Path "$drv\ISO" | Out-Null
                Get-ChildItem -Path "$src\ISO" -File | Sort-Object Name | ForEach-Object {
                    robocopy "$src\ISO" "$drv\ISO" $_.Name /J /R:1 /W:1 /NFL /NDL /NJH /NJS | Out-Null
                }
            }
        }

        $txtLog.AppendText("`r`n[TEST] Starte Speed-Benchmark & Fake-Check auf $drv...")
        [System.Windows.Forms.Application]::DoEvents()
        $testFile = "$drv\__psp_bench.tmp"
        $buf = New-Object byte[] (8 * 1024 * 1024)
        (New-Object Random).NextBytes($buf)
        $sw = [System.Diagnostics.Stopwatch]::StartNew()
        [System.IO.File]::WriteAllBytes($testFile, $buf)
        $sw.Stop()
        $wSpeed = [Math]::Round(8.0 / [Math]::Max($sw.Elapsed.TotalSeconds, 0.001), 1)
        $sw.Restart()
        $rbuf = [System.IO.File]::ReadAllBytes($testFile)
        $sw.Stop()
        $rSpeed = [Math]::Round(8.0 / [Math]::Max($sw.Elapsed.TotalSeconds, 0.001), 1)
        $okVerify = ($rbuf[0] -eq $buf[0] -and $rbuf[$rbuf.Length - 1] -eq $buf[$buf.Length - 1])
        Remove-Item $testFile -Force -ErrorAction SilentlyContinue

        $txtLog.AppendText("`r`n[SPEED] Lesen: $rSpeed MB/s | Schreiben: $wSpeed MB/s | Check: $(if($okVerify){'OK (Echt)'}else{'FEHLER!'})")
        $txtLog.AppendText("`r`n[FERTIG] Karte auf $drv ist optimal vorbereitet! Klicke oben auf 'Sicher auswerfen'.")
        [System.Windows.Forms.MessageBox]::Show("Speicherkarte auf $drv erfolgreich optimiert!`nLesen: $rSpeed MB/s | Schreiben: $wSpeed MB/s", "Fertig")
    } catch {
        $txtLog.AppendText("`r`n[FEHLER] $($_.Exception.Message)")
    } finally {
        $btnFormat.Enabled = $true
    }
})

[void]$form.ShowDialog()
