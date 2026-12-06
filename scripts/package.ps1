# Gera um zip em dist\ com o plugin, ferramentas e documentação.
# Uso:  .\scripts\package.ps1                  (RGBSplitGlitch)
#       .\scripts\package.ps1 -Plugin Chaser   (Chaser + ChaserGen + ChaserStudio)

param(
	[string]$Plugin = 'RGBSplitGlitch'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

switch ($Plugin) {
	'RGBSplitGlitch' {
		$version = '1.0.0'
		$zipName = "RGBSplitGlitch-v$version-win64.zip"
		$payload = @(
			'@dist\Release\RGBSplitGlitch.dll',
			'@README.md',
			'@LICENSE',
			'@tests\checklist.md'
		)
	}
	'Chaser' {
		$version = '0.1.0'
		$zipName = "SliceChaser-v$version-win64.zip"
		$payload = @(
			'@dist\Release\Chaser.dll',
			'@dist\Release\ChaserGen.exe',
			'@dist\Release\ChaserStudio.exe',
			'@README.md',
			'@LICENSE',
			'@docs\chaser.md',
			'@tests\checklist-chaser.md',
			'@tests\chaser-fixtures\advancedoutput-2x2.xml'
		)
	}
	default {
		throw "Plugin desconhecido: $Plugin. Use RGBSplitGlitch ou Chaser."
	}
}

& (Join-Path $PSScriptRoot 'build.ps1') -Plugin $Plugin
if ($LASTEXITCODE -ne 0) { throw 'Build falhou.' }

$stage = Join-Path $root 'dist\package'
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Path $stage -Force | Out-Null

foreach ($entry in $payload) {
	$relative = $entry.TrimStart('@')
	$source = Join-Path $root $relative
	if (-not (Test-Path $source)) { throw "Arquivo não encontrado: $source" }
	Copy-Item $source (Join-Path $stage (Split-Path $source -Leaf)) -Force
}

$zip = Join-Path $root "dist\$zipName"
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
Remove-Item $stage -Recurse -Force

Write-Host "Pacote: $zip" -ForegroundColor Green
