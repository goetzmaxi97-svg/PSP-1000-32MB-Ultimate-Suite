$outFile = Join-Path $PSScriptRoot "661.PBP"
$urls = @(
    "https://archive.org",
    "https://darthsternie.net"
)
foreach ($u in $urls) {
    try {
        Write-Host "Lade Sony OFW 6.61 von $u ..." -ForegroundColor Cyan
        Invoke-WebRequest -Uri $u -OutFile $outFile -UseBasicParsing
        if ((Test-Path $outFile) -and ((Get-Item $outFile).Length -gt 30000000)) {
            Write-Host "Erfolgreich heruntergeladen: $outFile" -ForegroundColor Green
            exit 0
        }
    } catch { }
}
Write-Host "Bitte 661.PBP manuell in diesen Ordner legen." -ForegroundColor Yellow
