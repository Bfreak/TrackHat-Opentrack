# TrackHat: turn off USB power saving (selective suspend) for the TrackHat sensor only.
#
# Windows may put an idle-looking USB camera to sleep ("USB selective suspend"); the sensor then stops sending
# frames and tracking freezes. This sets, for the sensor's own USB device nodes (every port it has been plugged
# into, found by its "TrackHat sensor" name and then by its USB vendor/product id):
#   Device Parameters: EnhancedPowerManagementEnabled = 0, SelectiveSuspendEnabled = 0,
#                      AllowIdleIrpInD3 = 0, DeviceSelectiveSuspended = 0
#   Device Manager > Power Management "Allow the computer to turn off this device": off
# The rest of the PC's power settings are left alone. Previous values are kept in
# HKLM\SOFTWARE\TrackHat\UsbPower so -Revert can put them back (the uninstaller does).
#
#   usb-power.ps1 [-Revert] [-DryRun] [-Pause] [-Elevate] [-NameLike '*TrackHat*']
#
# Needs administrator rights (the installer runs it elevated). Exit codes: 0 done, 2 no sensor known to Windows
# yet (plug it in and run again), 3 not administrator, 4 some device nodes couldn't be changed (the rest were),
# 1 nothing could be changed / other error. Log: %ProgramData%\TrackHat\usb-power.log
# See docs/trackhat/USB-POWER.md.
[CmdletBinding()]
param(
    [switch]$Revert,
    [switch]$DryRun,
    [switch]$Pause,
    [switch]$Elevate,      # Start menu shortcut: ask for administrator rights (UAC), then run with -Pause
    [string]$NameLike = '*TrackHat*'
)

$ErrorActionPreference = 'Stop'
$values = 'EnhancedPowerManagementEnabled', 'SelectiveSuspendEnabled', 'AllowIdleIrpInD3', 'DeviceSelectiveSuspended'
$backupRoot = 'HKLM:\SOFTWARE\TrackHat\UsbPower'
$logDir = Join-Path $env:ProgramData 'TrackHat'
$logFile = Join-Path $logDir 'usb-power.log'

function Log([string]$msg) {
    $line = '{0:yyyy-MM-dd HH:mm:ss}  {1}' -f (Get-Date), $msg
    Write-Host $msg
    try {
        if (-not (Test-Path $logDir)) { New-Item -ItemType Directory -Path $logDir -Force | Out-Null }
        Add-Content -Path $logFile -Value $line
    } catch { }
}

function Finish([int]$code) {
    if ($Pause) { Write-Host ''; Read-Host 'Press Enter to close' | Out-Null }
    exit $code
}

function Is-Admin {
    $p = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
    return $p.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

# the backup key name for a device instance id (registry key names can't contain '\')
function Backup-Key([string]$id) { return Join-Path $backupRoot ($id -replace '\\', '#') }

function Find-UsbIds {
    # The sensor's camera interface(s), present or not (Windows remembers every port it was plugged into).
    $named = @(Get-PnpDevice -ErrorAction SilentlyContinue | Where-Object { $_.FriendlyName -like $NameLike })
    $vidpid = @{}
    foreach ($d in $named) {
        Log ("found: {0}  [{1}]  {2}" -f $d.FriendlyName, $d.Class, $d.InstanceId)
        $ids = @($d.InstanceId)
        try {
            $parent = (Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName 'DEVPKEY_Device_Parent' -ErrorAction Stop).Data
            if ($parent) { $ids += $parent }
        } catch { }
        foreach ($id in $ids) {
            if ($id -match '^USB\\(VID_[0-9A-F]{4}&PID_[0-9A-F]{4})') { $vidpid[$Matches[1].ToUpper()] = $true }
        }
    }
    # every USB node with those ids: the composite device and its interfaces, on every port
    $nodes = @{}
    foreach ($vp in $vidpid.Keys) {
        Log "USB id: $vp"
        foreach ($d in @(Get-PnpDevice -ErrorAction SilentlyContinue | Where-Object { $_.InstanceId -like "USB\$vp*" })) {
            $nodes[$d.InstanceId] = $d.Status
        }
    }
    return $nodes
}

function Get-WmiPowerOff([string]$id) {
    # the checkbox's current state: 'True' / 'False', or 'unknown' (device not connected, or no such setting)
    try {
        $inst = @(Get-CimInstance -Namespace 'root\wmi' -ClassName 'MSPower_DeviceEnable' -ErrorAction Stop |
                  Where-Object { $_.InstanceName -like ($id + '*') })
        if ($inst.Count) { return [string][bool]$inst[0].Enable }
    } catch { }
    return 'unknown'
}

function Set-WmiPowerOff([string]$id, [bool]$enable) {
    # Device Manager's "Allow the computer to turn off this device to save power" (present devices only)
    try {
        $inst = @(Get-CimInstance -Namespace 'root\wmi' -ClassName 'MSPower_DeviceEnable' -ErrorAction Stop |
                  Where-Object { $_.InstanceName -like ($id + '*') })
        foreach ($i in $inst) {
            if ($i.Enable -ne $enable) {
                if (-not $DryRun) { Set-CimInstance -InputObject $i -Property @{ Enable = $enable } -ErrorAction Stop }
                Log ("  power management checkbox: {0}" -f ($(if ($enable) { 'on' } else { 'off' })))
            }
        }
    } catch { Log "  power management checkbox: not available ($($_.Exception.Message))" }
}

function Apply([string]$id) {
    $key = "HKLM:\SYSTEM\CurrentControlSet\Enum\$id\Device Parameters"
    Log "apply: $id"
    if (-not $DryRun) {
        if (-not (Test-Path $key)) { New-Item -Path $key -Force | Out-Null }
        $bk = Backup-Key $id
        if (-not (Test-Path $bk)) {
            # first run for this device: remember what was there ("absent" if nothing)
            New-Item -Path $bk -Force | Out-Null
            foreach ($v in $values) {
                $old = (Get-ItemProperty -Path $key -Name $v -ErrorAction SilentlyContinue).$v
                $store = if ($null -eq $old) { 'absent' } else { [string]$old }
                New-ItemProperty -Path $bk -Name $v -Value $store -PropertyType String -Force | Out-Null
            }
            New-ItemProperty -Path $bk -Name 'PowerOffAllowed' -Value (Get-WmiPowerOff $id) -PropertyType String -Force | Out-Null
        }
        foreach ($v in $values) { New-ItemProperty -Path $key -Name $v -Value 0 -PropertyType DWord -Force | Out-Null }
    }
    Set-WmiPowerOff $id $false
}

function Restore([string]$bk) {
    $id = (Split-Path $bk -Leaf) -replace '#', '\'
    $key = "HKLM:\SYSTEM\CurrentControlSet\Enum\$id\Device Parameters"
    Log "revert: $id"
    if (-not $DryRun) {
        if (Test-Path $key) {
            foreach ($v in $values) {
                $old = (Get-ItemProperty -Path $bk -Name $v -ErrorAction SilentlyContinue).$v
                if ($old -eq 'absent' -or $null -eq $old) {
                    Remove-ItemProperty -Path $key -Name $v -ErrorAction SilentlyContinue
                } else {
                    New-ItemProperty -Path $key -Name $v -Value ([int]$old) -PropertyType DWord -Force | Out-Null
                }
            }
        }
        # tick "Allow the computer to turn off this device" again only if it was ticked before
        $was = (Get-ItemProperty -Path $bk -Name 'PowerOffAllowed' -ErrorAction SilentlyContinue).PowerOffAllowed
        if ($was -eq 'True') { Set-WmiPowerOff $id $true }
        Remove-Item -Path $bk -Force
    } elseif ((Get-ItemProperty -Path $bk -Name 'PowerOffAllowed' -ErrorAction SilentlyContinue).PowerOffAllowed -eq 'True') {
        Set-WmiPowerOff $id $true
    }
}

function Restart-Sensor([hashtable]$nodes) {
    # the new values are read when the device starts: restart the present composite device(s) now
    $pnputil = Join-Path $env:SystemRoot 'System32\pnputil.exe'
    foreach ($id in $nodes.Keys) {
        if ($nodes[$id] -ne 'OK' -or $id -match '&MI_') { continue }
        if ($DryRun) { Log "would restart: $id"; continue }
        try {
            # /restart-device needs Windows 10 2004 or later
            $out = & $pnputil /restart-device "$id" 2>&1
            if ($LASTEXITCODE -eq 0) { Log "restarted: $id" }
            else { Log "couldn't restart $id (unplug and replug the sensor once): $out" }
        } catch { Log "couldn't restart $id (unplug and replug the sensor once): $($_.Exception.Message)" }
    }
}

if ($Elevate -and -not (Is-Admin)) {
    $a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', ('"{0}"' -f $PSCommandPath), '-Pause')
    if ($Revert) { $a += '-Revert' }
    try { Start-Process -FilePath (Join-Path $PSHOME 'powershell.exe') -Verb RunAs -ArgumentList $a | Out-Null; exit 0 }
    catch { Write-Host 'Administrator rights are needed to change USB power settings.'; Read-Host 'Press Enter to close' | Out-Null; exit 3 }
}
if ($Elevate) { $Pause = $true }

try {
    Log ("TrackHat USB power: {0}{1}" -f ($(if ($Revert) { 'revert' } else { 'apply' })), ($(if ($DryRun) { ' (dry run)' } else { '' })))
    if (-not $DryRun -and -not (Is-Admin)) { Log 'needs administrator rights'; Finish 3 }

    if ($Revert) {
        if (Test-Path $backupRoot) {
            # one device at a time: a failure leaves that device's backup in place for a later revert
            $failed = 0
            foreach ($bk in @(Get-ChildItem -Path $backupRoot)) {
                try { Restore $bk.PSPath } catch { $failed++; Log "  failed: $($_.Exception.Message)" }
            }
            if (-not $DryRun -and @(Get-ChildItem -Path $backupRoot).Count -eq 0) {
                Remove-Item -Path $backupRoot -Force -ErrorAction SilentlyContinue
            }
            if ($failed) { Log "$failed device node(s) couldn't be reverted"; Finish 4 }
        } else { Log 'nothing to revert' }
        Finish 0
    }

    $nodes = Find-UsbIds
    if ($nodes.Count -eq 0) {
        Log 'No TrackHat sensor is known to Windows yet. Plug it in and run "TrackHat sensor - USB power fix" from the Start menu.'
        Finish 2
    }
    # one node at a time: Windows may refuse an old port's entry, which mustn't stop the others
    $failed = 0
    foreach ($id in $nodes.Keys) {
        try { Apply $id } catch { $failed++; Log "  failed: $($_.Exception.Message)" }
    }
    if ($failed -eq $nodes.Count) { Log 'no device node could be changed'; Finish 1 }
    Restart-Sensor $nodes
    Log ("done: {0} device node(s){1}" -f ($nodes.Count - $failed), ($(if ($failed) { ", $failed failed" } else { '' })))
    Finish ($(if ($failed) { 4 } else { 0 }))
} catch {
    Log "error: $($_.Exception.Message)"
    Finish 1
}
