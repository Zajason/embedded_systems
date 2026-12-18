# run_on_board.ps1 -- Exercise 1: run the prebuilt standalone apps on the AUP-ZU3 over JTAG
# and save their UART output.
#
#   .\scripts\run_on_board.ps1                              # every run in the default list
#   .\scripts\run_on_board.ps1 -Runs ex1_optimized_O3       # one run
#   .\scripts\run_on_board.ps1 -Com COM5                    # choose the serial port
#
# Board: BOOT switch on JTAG, USB-JTAG/UART cable connected, power on.
# For each run <design>_<Olevel> it opens the board's UART (115200 8N1), programs the board
# with xsdb (scripts/run_board.tcl: bitstream + PS init + ELF), records everything the app
# prints until its final "Done." line, and saves it to
#   results/board/<design>_<Olevel>.txt
# plus one summary row per run in results/board_summary.csv.
# Needs the files made by scripts/build_sw.py in build/lab/<design>/.
param(
	[string[]]$Runs = @(
		'ex1_baseline_O2', 'ex1_optimized_O2',     # 1B, 1C
		'ex1_optimized_O3', 'ex1_baseline_O3',     # 1E
		'ex2_bits4_O2', 'ex2_bits10_O2'),          # Exercise 2 designs, speed + quality vs. float
	[string]$Com = '',
	[int]$TimeoutSec = 300
)
$ErrorActionPreference = 'Stop'
$Lab6 = Split-Path -Parent $PSScriptRoot
$Xsdb = 'C:\AMDDesignTools\2026.2\Vitis\bin\xsdb.bat'
$OutDir = Join-Path $Lab6 'results\board'
New-Item -ItemType Directory -Force $OutDir | Out-Null
$Summary = Join-Path $Lab6 'results\board_summary.csv'
if (-not (Test-Path $Summary)) {
	'run,date,hw_ticks_per_image,hw_us_per_image,sw_ticks_per_image,sw_us_per_image,speedup,max_pixel_error,psnr_db' |
		Out-File -Encoding ascii $Summary
}

# --- serial port: given, or the only one present, or ask
if (-not $Com) {
	$ports = [System.IO.Ports.SerialPort]::GetPortNames() | Sort-Object -Unique
	Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match '\(COM\d+\)' } |
		ForEach-Object { Write-Host "  found: $($_.Name)" }
	if ($ports.Count -eq 1) { $Com = $ports[0] }
	else { throw "Several or no serial ports ($($ports -join ', ')). Run again with -Com COMx (see Device Manager > Ports)." }
}
Write-Host "UART: $Com @ 115200"

foreach ($run in $Runs) {
	if ($run -notmatch '^(.+)_(O[0-3])$') { throw "Bad run name $run (expected <design>_O<n>)" }
	$design = $Matches[1]
	$dir = Join-Path $Lab6 "build\lab\$design"
	$bit = Join-Path $dir 'design.bit'
	$init = Join-Path $dir 'psu_init.tcl'
	$elf = Join-Path $dir "$run.elf"
	foreach ($f in @($bit, $init, $elf)) { if (-not (Test-Path $f)) { throw "Missing $f - build it first (scripts/build_sw.py)" } }

	Write-Host "`n=== $run ==="
	$port = New-Object System.IO.Ports.SerialPort $Com, 115200, 'None', 8, 'One'
	$port.ReadTimeout = 200
	$port.Open()
	$port.DiscardInBuffer()
	$text = New-Object System.Text.StringBuilder
	try {
		# program + start (xsdb exits once the app is running; the app keeps printing)
		$tcl = Join-Path $PSScriptRoot 'run_board.tcl'
		$xsdbLog = Join-Path $OutDir "$run.xsdb.log"
		$p = Start-Process -FilePath $Xsdb -ArgumentList @("`"$tcl`"", "`"$bit`"", "`"$init`"", "`"$elf`"") `
			-NoNewWindow -PassThru -RedirectStandardOutput $xsdbLog
		$deadline = (Get-Date).AddSeconds($TimeoutSec)
		while ((Get-Date) -lt $deadline) {
			$chunk = $port.ReadExisting()
			if ($chunk) { [void]$text.Append($chunk); Write-Host -NoNewline $chunk }
			if ($text.ToString() -match '(?m)^Done\.\s*$' -or $text.ToString() -match 'ERROR: timeout') { break }
			Start-Sleep -Milliseconds 100
		}
		Start-Sleep -Milliseconds 300
		[void]$text.Append($port.ReadExisting())
		$p.WaitForExit(30000) | Out-Null
	} finally { $port.Close() }

	$out = $text.ToString()
	$file = Join-Path $OutDir "$run.txt"
	"# $run  $(Get-Date -Format s)  ($Com)`r`n$out" | Out-File -Encoding utf8 $file
	if ($out -notmatch 'Speed-Up') {
		Write-Warning "$run : no complete output within $TimeoutSec s (saved what arrived to $file; xsdb log: $xsdbLog)"
		continue
	}
	$num = { param($re) if ($out -match $re) { $Matches[1] } else { '' } }
	$row = @($run, (Get-Date -Format s),
		(& $num 'Hardware time / image :\s*([0-9.]+) ticks'), (& $num 'Hardware time / image :\s*[0-9.]+ ticks\s+\(\s*([0-9.]+) us'),
		(& $num 'Software time / image :\s*([0-9.]+) ticks'), (& $num 'Software time / image :\s*[0-9.]+ ticks\s+\(\s*([0-9.]+) us'),
		(& $num 'Speed-Up\s*:\s*([0-9.]+)'), (& $num 'Max pixel error :\s*(\d+)'), (& $num 'PSNR\s*:\s*([0-9.]+) dB')) -join ','
	$row | Out-File -Encoding ascii -Append $Summary
	Write-Host "`nsaved $file"
}
Write-Host "`nSummary: $Summary"
Get-Content $Summary
