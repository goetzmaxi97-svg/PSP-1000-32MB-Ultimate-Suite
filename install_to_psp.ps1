$drive = Read-Host "Laufwerksbuchstabe deines PSP Memory Sticks eingeben (z.B. E)"
$target = "${drive}:\"
if (-not (Test-Path $target)) { Write-Host "Laufwerk $target nicht gefunden!" -ForegroundColor Red; exit 1 }
foreach ($dir in @("PSP", "ISO", "seplugins")) {
    if (Test-Path ".\$dir") {
        Write-Host "Kopiere $dir nach $target ..." -ForegroundColor Cyan
        Copy-Item ".\$dir" -Destination $target -Recurse -Force
    }
}
Write-Host "Fertig! Druecke jetzt im PSP-XMB SELECT -> RESTART VSH." -ForegroundColor Green
