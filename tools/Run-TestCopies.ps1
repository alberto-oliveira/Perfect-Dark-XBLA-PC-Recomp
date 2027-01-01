<#
.SYNOPSIS
  Starts the dev build and its network-test copies, each on a chosen monitor.

.DESCRIPTION
  Starts perfect_dark.exe from out\build\win-amd64-release (the host), then the
  client copies in <workspace>\pd-clients: pd-client and pd-client-2 for the main
  clone (F:\Workspace\git\pd), pd-wt-client and pd-wt-client-2 for the worktree
  (F:\Workspace\git\pd-wt).

  The main clone's copies open on monitor 1 and the worktree's on monitor 2, so
  both sets can run at the same time (each set has its own net_address values in
  its perfect_dark.toml files). On its monitor a set is always laid out the same way:

      +-----------------------+
      |        [ host ]       |
      | [client 1] [client 2] |
      +-----------------------+

  With four copies (only with -Folders) the host is at the top left and client 3 at the top right.

  -Monitors chooses other monitors: one number for every copy (2), or one per copy
  in the order host, client 1, client 2 (1,2,2 or "1 2 2"; it is split here, because
  a list given through powershell -File, as the .bat does, arrives as one string).
  1 = primary, 2 = second monitor, ...; 0 = Windows decides, and nothing is moved.

  Everything is passed as command-line flags (--monitor=N, --audio_mute,
  --no-mnk_mouse), which apply to this run only and are not saved. A
  perfect_dark.toml line for the same setting wins over its flag, so leave
  monitor, audio_mute and mnk_mouse out of the configs.

  Only the window is made smaller: the game still renders at its own Resolution
  setting (one other than 1280x720 crops the picture) and scales the result.

  The script ends by listing the process ids it started. Close the copies with
  those ids, not by name: the other set may be running too.

.PARAMETER Mute
  Start the client copies with the sound off (audio_mute). The host keeps sound.

.PARAMETER MuteAll
  Start every copy with the sound off, the host included.

.PARAMETER FreeMouse
  The client copies never capture the mouse (mnk_mouse off), so the pointer moves
  freely in and out of their windows; the mouse does not aim in them. The host
  keeps mouse aiming.

.PARAMETER TestPipe
  Start every copy with the test pipe on (pd_test_pipe): each reads commands
  from test_cmd.txt beside its exe, and logs every stage, menu and highlighted
  row ([test] lines), which is how a menu path is recorded for a test script.

.PARAMETER ExtraArgs
  Settings given to every copy for this run, as command-line flags, e.g.
  -ExtraArgs pd_file_override (several: space or comma separated; the leading
  -- is added when missing).
.PARAMETER Scenario
  Run a test script in every copy (tools\test-scripts, see its README.md): the
  host gets lobby-host.txt then <scenario>\host.txt; client N gets
  lobby-client.txt then <scenario>\client<N>.txt, or <scenario>\client.txt when
  there is none. In the scripts, {players} becomes the number of copies,
  {clients} that minus one, and {copy} the copy's number (0 = host). Turns on
  the test pipe, and gives every copy the same empty signal folder,
  out\test-sync (pd_test_sync_dir).

.PARAMETER Vars
  Values for a scenario's own placeholders, as name=value pairs (comma or space
  separated): -Vars stage=0x2F turns {stage} into 0x2F in every copy's script.
  A placeholder left unfilled stops the run before anything starts.

.EXAMPLE
  .\tools\Run-TestCopies.ps1 -Copies 3 -Scenario basic
.EXAMPLE
  .\tools\Run-TestCopies.ps1 -Scenario solo-pick -Vars stage=0x2F
.EXAMPLE
  .\tools\Run-TestCopies.ps1                       # host + client on this checkout's monitor
.EXAMPLE
  .\tools\Run-TestCopies.ps1 -Copies 3 -Mute -FreeMouse
.EXAMPLE
  .\tools\Run-TestCopies.ps1 -Copies 3 -MuteAll
#>
param(
    [ValidateRange(1, 4)][int]$Copies = 2,
    [string[]]$Monitors = @(),
    [switch]$Mute,
    [switch]$MuteAll,
    [switch]$FreeMouse,
    [switch]$TestPipe,
    [string]$Scenario = '',
    [string[]]$Folders = @(),
    [string[]]$ExtraArgs = @(),
    [string[]]$Vars = @(),
    [int]$DelaySeconds = 2
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
# Through powershell -File a list arrives as one string, as with -Monitors: split it.
$Folders = @(($Folders -join ',') -split ',' | Where-Object { $_ -ne '' })
# Extra settings for every copy, e.g. -ExtraArgs --pd_file_override (space or comma separated).
# A name without dashes gets them (through powershell -File a value starting with '-'
# can be taken for a parameter name), so -ExtraArgs pd_file_override works too.
$ExtraArgs = @(($ExtraArgs -join ' ') -split '[,\s]+' | Where-Object { $_ -ne '' } |
    ForEach-Object { if ($_.StartsWith('-')) { $_ } else { "--$_" } })
# The scenario's own placeholders: "stage=0x2F,name=x" -> @{ stage = '0x2F'; name = 'x' }.
$varTable = @{}
foreach ($pair in @(($Vars -join ',') -split '[,\s]+' | Where-Object { $_ -ne '' })) {
    $name, $value = $pair -split '=', 2
    if (-not $name -or $null -eq $value) { throw "Not a name=value pair: '$pair'" }
    $varTable[$name] = $value
}
if ($Folders.Count -eq 0) {
    if ($Copies -gt 3) { throw 'A fourth copy has no usual folder: name all four with -Folders' }
    # <workspace>\git\pd -> <workspace>\pd-clients\pd-client, as in Copy-TestCopies.ps1.
    $clientsDir = Join-Path (Split-Path -Parent (Split-Path -Parent $repo)) 'pd-clients'
    $name = Split-Path -Leaf $repo   # pd, or pd-wt for the worktree
    $Folders = @((Join-Path $repo 'out\build\win-amd64-release'), (Join-Path $clientsDir "$name-client"), (Join-Path $clientsDir "$name-client-2"))
}
if ($Monitors.Count -eq 0) {
    # The main clone on monitor 1, a worktree on monitor 2. In a worktree .git is a
    # small file pointing to the main clone; in the main clone it is a folder.
    $isWorktree = Test-Path -LiteralPath (Join-Path $repo '.git') -PathType Leaf
    $Monitors = if ($isWorktree) { @('2') } else { @('1') }
}

# "1,2,2", "1 2 2" or 1,2,2 -> 1, 2, 2
$monitorList = @(($Monitors -join ',') -split '[,;\s]+' | Where-Object { $_ -ne '' } | ForEach-Object {
    $n = 0
    if (-not [int]::TryParse($_, [ref]$n) -or $n -lt 0) { throw "Not a monitor number: '$_'" }
    $n
})
# One number is for every copy.
if ($monitorList.Count -eq 1) { $monitorList = @($monitorList[0]) * $Copies }

# A scenario: check its files before starting anything, and empty the signal folder.
$scripts = Join-Path $PSScriptRoot 'test-scripts'
$syncDir = Join-Path $repo 'out\test-sync'
if ($Scenario) {
    $TestPipe = $true
    $scenarioDir = Join-Path $scripts $Scenario
    if (-not (Test-Path (Join-Path $scenarioDir 'host.txt'))) { throw "No scenario '$Scenario' (no $scenarioDir\host.txt)" }
    if (Test-Path $syncDir) { Remove-Item -LiteralPath $syncDir -Recurse -Force }
    New-Item -ItemType Directory -Path $syncDir | Out-Null
}

# The script for copy $i: its role's lobby part, then the scenario's part, with
# the placeholders filled in.
function Get-CopyScript([int]$i) {
    if ($i -eq 0) {
        $parts = @((Join-Path $scripts 'lobby-host.txt'), (Join-Path $scenarioDir 'host.txt'))
    } else {
        $own = Join-Path $scenarioDir "client$i.txt"
        if (-not (Test-Path $own)) { $own = Join-Path $scenarioDir 'client.txt' }
        if (-not (Test-Path $own)) { throw "No $own for client $i" }
        $parts = @((Join-Path $scripts 'lobby-client.txt'), $own)
    }
    $text = ($parts | ForEach-Object { Get-Content -LiteralPath $_ -Raw }) -join "`r`n"
    $text = $text.Replace('{players}', "$Copies").Replace('{clients}', "$($Copies - 1)").Replace('{copy}', "$i")
    foreach ($name in $varTable.Keys) { $text = $text.Replace("{$name}", $varTable[$name]) }
    # A placeholder nobody filled would reach the game as text: stop here instead.
    $left = [regex]::Matches($text, '\{[a-z_]+\}') | ForEach-Object { $_.Value } | Sort-Object -Unique
    if ($left) { throw "Scenario '$Scenario' needs -Vars for: $($left -join ', ')" }
    return $text
}

$started = @()   # the copies started: process, monitor and number (0 = host)
for ($i = 0; $i -lt $Copies; $i++) {
    $folder = $Folders[$i]
    $exe = Join-Path $folder 'perfect_dark.exe'
    if (-not (Test-Path $exe)) { throw "No perfect_dark.exe in $folder" }

    # The game reads test_cmd.txt beside its exe (and deletes it once read).
    if ($Scenario) {
        Set-Content -LiteralPath (Join-Path $folder 'test_cmd.txt') -Value (Get-CopyScript $i) -Encoding Ascii
    }

    $gameArgs = @()
    $monitor = if ($i -lt $monitorList.Count) { $monitorList[$i] } else { 0 }
    if ($monitor -gt 0) { $gameArgs += "--monitor=$monitor" }
    $isClient = $i -gt 0   # copy 0 is the host
    if ($MuteAll -or ($isClient -and $Mute)) { $gameArgs += '--audio_mute' }
    if ($isClient -and $FreeMouse) { $gameArgs += '--no-mnk_mouse' }
    if ($TestPipe) { $gameArgs += '--pd_test_pipe' }
    if ($Scenario) { $gameArgs += "--pd_test_sync_dir=$syncDir" }
    $gameArgs += $ExtraArgs

    Write-Host "Starting $exe $($gameArgs -join ' ')"
    if ($gameArgs.Count -gt 0) {
        $process = Start-Process -FilePath $exe -WorkingDirectory $folder -ArgumentList $gameArgs -PassThru
    } else {
        $process = Start-Process -FilePath $exe -WorkingDirectory $folder -PassThru
    }
    $started += [pscustomobject]@{ Process = $process; Monitor = $monitor; Copy = $i }
    # A short gap so the copies don't all load the game data at the same moment.
    if ($i -lt $Copies - 1) { Start-Sleep -Seconds $DelaySeconds }
}

Write-Host "Started process ids: $(($started | ForEach-Object { $_.Process.Id }) -join ',')"

# ---- Layout: the host in the middle of the top half, the clients side by side below ----
$placed = @($started | Where-Object { $_.Monitor -gt 0 })
if ($placed.Count -eq 0) { return }

# Window functions from the Windows API. DPI-aware, so the monitor's size and the
# window's position are both in real pixels.
Add-Type -Namespace PdTest -Name Win32 -MemberDefinition @'
public struct RECT { public int Left, Top, Right, Bottom; }
[DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr hWnd, int x, int y, int w, int h, bool repaint);
[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT r);
[DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr hWnd, out RECT r);
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
'@
Add-Type -AssemblyName System.Windows.Forms
[void][PdTest.Win32]::SetProcessDPIAware()

# The window of a started copy, once it is shown (0 if it never appears).
function Wait-Window($process) {
    for ($t = 0; $t -lt 60; $t++) {   # up to 30 seconds
        $process.Refresh()
        if ($process.HasExited) { return [IntPtr]::Zero }
        if ($process.MainWindowHandle -ne [IntPtr]::Zero) { return $process.MainWindowHandle }
        Start-Sleep -Milliseconds 500
    }
    return [IntPtr]::Zero
}

$windows = @($placed | ForEach-Object { Wait-Window $_.Process })
# The game fits its window to its saved size just after showing it: wait for
# that, so it doesn't undo the move.
Start-Sleep -Seconds 1

for ($k = 0; $k -lt $placed.Count; $k++) {
    $copy = $placed[$k].Copy
    $window = $windows[$k]
    if ($window -eq [IntPtr]::Zero) { Write-Warning "Copy ${copy}: its window didn't appear; not placed"; continue }

    # The monitor the game opened on, minus the taskbar, cut in quarters.
    $area = [System.Windows.Forms.Screen]::FromHandle($window).WorkingArea
    $halfWidth = [int][math]::Floor($area.Width / 2)
    $halfHeight = [int][math]::Floor($area.Height / 2)

    # The title bar and borders around the picture (window size minus picture size).
    $outer = New-Object PdTest.Win32+RECT
    $inner = New-Object PdTest.Win32+RECT
    [void][PdTest.Win32]::GetWindowRect($window, [ref]$outer)
    [void][PdTest.Win32]::GetClientRect($window, [ref]$inner)
    $frameWidth = ($outer.Right - $outer.Left) - $inner.Right
    $frameHeight = ($outer.Bottom - $outer.Top) - $inner.Bottom

    # The largest 16:9 picture whose window fits in a quarter of the monitor.
    $pictureWidth = [int][math]::Floor([math]::Min($halfWidth - $frameWidth, ($halfHeight - $frameHeight) * 16 / 9))
    $width = $pictureWidth + $frameWidth
    $height = [int][math]::Floor($pictureWidth * 9 / 16) + $frameHeight

    # The middle of the copy's place: top centre, bottom left or bottom right.
    $centreX = switch ($copy) {
        0 { if ($Copies -gt 3) { $area.Left + [int]($halfWidth / 2) } else { $area.Left + $halfWidth } }
        1 { $area.Left + [int]($halfWidth / 2) }
        default { $area.Left + $halfWidth + [int]($halfWidth / 2) }
    }
    $top = if ($copy -eq 0 -or $copy -eq 3) { $area.Top } else { $area.Top + $halfHeight }
    [void][PdTest.Win32]::MoveWindow($window, $centreX - [int]($width / 2), $top, $width, $height, $true)
    Write-Host "Copy ${copy}: monitor $($placed[$k].Monitor), window $width x $height"
}
