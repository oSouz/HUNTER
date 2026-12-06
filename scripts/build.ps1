# Build dos plugins FFGL (Release x64) e execução dos testes.
# Uso:  .\scripts\build.ps1                       (RGBSplitGlitch + testes)
#       .\scripts\build.ps1 -Plugin Chaser        (Chaser + ChaserGen + ChaserStudio + testes)
#       .\scripts\build.ps1 -Plugin SliceSuite    (os nove plugins da suíte + testes)
#       .\scripts\build.ps1 -All                  (tudo)
#       .\scripts\build.ps1 -Debug                (Debug, sem testes)
#       .\scripts\build.ps1 -NoTests              (só compila)

param(
	[switch]$Debug,
	[switch]$NoTests,
	[string]$Plugin = 'RGBSplitGlitch',
	[switch]$All
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$config = if ($Debug) { 'Debug' } else { 'Release' }

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) {
	throw 'vswhere.exe não encontrado. Instale o Visual Studio 2022 com o workload C++.'
}

$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' |
	Select-Object -First 1
if (-not $msbuild) {
	throw 'MSBuild não encontrado. Instale o workload "Desktop development with C++".'
}

function Build-Project([string]$project) {
	Write-Host "==> Compilando $project ($config|x64)" -ForegroundColor Cyan
	& $msbuild (Join-Path $root "build\$project.vcxproj") `
		/p:Configuration=$config /p:Platform=x64 /m /v:minimal
	if ($LASTEXITCODE -ne 0) { throw "Falha no build de $project (exit $LASTEXITCODE)" }
}

function Build-Harness {
	Write-Host '==> Compilando harness de testes' -ForegroundColor Cyan
	& $msbuild (Join-Path $root 'tests\harness\harness.vcxproj') `
		/p:Configuration=Release /p:Platform=x64 /m /v:minimal
	if ($LASTEXITCODE -ne 0) { throw "Falha no build do harness (exit $LASTEXITCODE)" }
}

$plugins = if ($All) { @('RGBSplitGlitch', 'Chaser', 'SliceSuite') } else { @($Plugin) }

foreach ($name in $plugins) {
	switch ($name) {
		'RGBSplitGlitch' {
			Build-Project 'RGBSplitGlitch'

			$dll = Join-Path $root "dist\$config\RGBSplitGlitch.dll"
			if (-not (Test-Path $dll)) { throw "DLL não encontrado em $dll" }
			Write-Host "OK: $dll" -ForegroundColor Green

			if (-not ($Debug -or $NoTests)) {
				Build-Harness
				Write-Host '==> Rodando testes (shader + pixels)' -ForegroundColor Cyan
				& (Join-Path $root 'dist\Release\ffgl_harness.exe') $dll
				if ($LASTEXITCODE -ne 0) { throw 'Testes falharam.' }
			}
		}

		'Chaser' {
			Build-Project 'Chaser'
			Build-Project 'ChaserGen'
			Build-Project 'ChaserStudio'

			$dll = Join-Path $root "dist\$config\Chaser.dll"
			$gen = Join-Path $root "dist\$config\ChaserGen.exe"
			$studio = Join-Path $root "dist\$config\ChaserStudio.exe"
			if (-not (Test-Path $dll)) { throw "DLL não encontrado em $dll" }
			if (-not (Test-Path $gen)) { throw "ChaserGen não encontrado em $gen" }
			if (-not (Test-Path $studio)) { throw "ChaserStudio não encontrado em $studio" }
			Write-Host "OK: $dll" -ForegroundColor Green
			Write-Host "OK: $gen" -ForegroundColor Green
			Write-Host "OK: $studio" -ForegroundColor Green

			if (-not ($Debug -or $NoTests)) {
				$fixtures = Join-Path $root 'tests\chaser-fixtures'

				Write-Host '==> Testes do gerador' -ForegroundColor Cyan
				& $gen --selftest $fixtures
				if ($LASTEXITCODE -ne 0) { throw 'Testes do gerador falharam.' }

				Build-Harness
				Write-Host '==> Testes do plugin (slices + shader)' -ForegroundColor Cyan
				& (Join-Path $root 'dist\Release\ffgl_harness.exe') --fixtures $fixtures $dll
				if ($LASTEXITCODE -ne 0) { throw 'Testes do plugin falharam.' }
			}
		}

		'SliceSuite' {
			$sliceProjects = @(
				'SliceMask',
				'SliceSampler',
				'SliceOutliner',
				'SliceWiper',
				'SliceBumper',
				'SliceRandom',
				'SliceTiler',
				'SliceDelayer',
				'SliceLightning'
			)

			foreach ($project in $sliceProjects) {
				Build-Project $project
				$dll = Join-Path $root "dist\$config\$project.dll"
				if (-not (Test-Path $dll)) { throw "DLL não encontrado em $dll" }
				Write-Host "OK: $dll" -ForegroundColor Green
			}

			if (-not ($Debug -or $NoTests)) {
				$fixtures = Join-Path $root 'tests\chaser-fixtures'
				Build-Harness
				Write-Host '==> Testes dos plugins da suíte (slices + shader)' -ForegroundColor Cyan
				foreach ($project in $sliceProjects) {
					$dll = Join-Path $root "dist\$config\$project.dll"
					& (Join-Path $root 'dist\Release\ffgl_harness.exe') --fixtures $fixtures $dll
					if ($LASTEXITCODE -ne 0) { throw "Testes falharam: $project" }
				}
			}
		}

		default { throw "Plugin desconhecido: $name" }
	}
}
