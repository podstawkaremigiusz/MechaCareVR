# MechaCare - pobieranie obrazow z Wikimedia Commons (domena publiczna).
# Uruchamiane przez 0b_Pobierz_obrazy.bat. Pliki trafiaja do folderu, w ktorym lezy ten skrypt.
$ErrorActionPreference = 'Continue'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$ua = 'MechaCareVR/1.0 (projekt studencki PW; obrazy z domeny publicznej)'
$base = 'https://commons.wikimedia.org/wiki/Special:FilePath/'
$obrazy = @(
  @('chelmonski_bociany.jpg',    'J%C3%B3zef_Che%C5%82mo%C5%84ski_-_Bociany_-_01_(MP_561_MNW).jpg'),
  @('matejko_stanczyk.jpg',      'Jan_Matejko,_Sta%C5%84czyk.jpg'),
  @('boznanska_dziewczynka.jpg', 'Olga_Bozna%C5%84ska_1894_Dziewczynka_chryzantemy.jpg'),
  @('szyszkin_poranek.jpg',      'Shishkin,_Ivan_-_Morning_in_a_Pine_Forest.jpg'),
  @('vangogh_sloneczniki.jpg',   'Vincent_van_Gogh_-_Sunflowers_(1888,_National_Gallery_London).jpg'),
  @('monet_lilie.jpg',           'Claude_Monet_-_Water_Lilies_and_Japanese_Bridge.jpg')
)
$ok = 0
foreach ($o in $obrazy) {
  $cel = Join-Path $dir $o[0]
  if ((Test-Path $cel) -and ((Get-Item $cel).Length -gt 20000)) { Write-Host "  jest juz:  $($o[0])"; $ok++; continue }
  $url = $base + $o[1] + '?width=1600'
  try {
    Invoke-WebRequest -Uri $url -OutFile $cel -UserAgent $ua -UseBasicParsing -TimeoutSec 60
    Write-Host "  pobrano:   $($o[0])"
    $ok++
  } catch {
    Write-Host "  BLAD:      $($o[0]) - $($_.Exception.Message)"
  }
  Start-Sleep -Milliseconds 700
}
Write-Host ""
Write-Host "Gotowe: $ok z $($obrazy.Count) obrazow."
