# Instala um plugin na pasta Extra Effects do Resolume.
# Uso:  .\scripts\install.ps1                       (RGBSplitGlitch, Release)
#       .\scripts\install.ps1 -Plugin Chaser        (Chaser)
#       .\scripts\install.ps1 -Plugin SliceSuite    (os nove plugins da suíte)
#       .\scripts\install.ps1 -Plugin Chaser -Debug
#       .\scripts\install.ps1 -Plugin SliceSuite -Uninstall

param(
	[switch]$Debug,
	[switch]$Uninstall,
	[string]$Plugin = 'RGBSplitGlitch'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$config = if ($Debug) { 'Debug' } else { 'Release' }

$files = @{
	'RGBSplitGlitch' = @('RGBSplitGlitch.dll')
	'Chaser'         = @('Chaser.dll')
	'SliceSuite'     = @(
		'SliceMask.dll',
		'SliceSampler.dll',
		'SliceOutliner.dll',
		'SliceWiper.dll',
		'SliceBumper.dll',
		'SliceRandom.dll',
		'SliceTiler.dll',
		'SliceDelayer.dll',
		'SliceLightning.dll'
	)
}

if (-not $files.ContainsKey($Plugin)) {
	throw "Plugin desconhecido: $Plugin. Use RGBSplitGlitch, Chaser ou SliceSuite."
}
$filenames = $files[$Plugin]

# Resolume 7 usa "Documents\Resolume Arena"; versões antigas usavam "Documents\Resolume".
$candidates = @(
	(Join-Path $HOME 'Documents\Resolume Arena\Extra Effects'),
	(Join-Path $HOME 'Documents\Resolume\Extra Effects')
)

$target = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $target) {
	$target = $candidates[0]
	New-Item -ItemType Directory -Path $target -Force | Out-Null
	Write-Host "Pasta criada: $target" -ForegroundColor Yellow
}

if ($Uninstall) {
	foreach ($filename in $filenames) {
		$dest = Join-Path $target $filename
		if (Test-Path $dest) {
			Remove-Item $dest -Force
			Write-Host "Removido: $dest" -ForegroundColor Green
		} else {
			Write-Host "Nada para remover em $dest"
		}
	}
	exit 0
}

foreach ($filename in $filenames) {
	$src = Join-Path $root "dist\$config\$filename"
	if (-not (Test-Path $src)) {
		throw "DLL não encontrado em $src. Rode .\scripts\build.ps1 -Plugin $Plugin primeiro."
	}

	$dest = Join-Path $target $filename
	Copy-Item $src $dest -Force
	Write-Host "Instalado: $dest" -ForegroundColor Green
}
Write-Host 'Reinicie o Resolume Arena para carregar os plugins.' -ForegroundColor Yellow

if ($Plugin -eq 'Chaser') {
	Write-Host ''
	Write-Host 'Próximo passo: gere o chaser.xml com o ChaserGen:' -ForegroundColor Cyan
	Write-Host '  .\dist\Release\ChaserGen.exe --all-modes' -ForegroundColor Gray
	Write-Host 'O plugin lê %USERPROFILE%\Documents\SliceChaser\chaser.xml.' -ForegroundColor Gray
}
