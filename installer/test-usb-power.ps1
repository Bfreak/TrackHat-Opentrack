# Test of usb-power.ps1 without a sensor or administrator rights: Windows' device list, registry and WMI are
# replaced by in-memory fakes. A sensor remembered on two ports (old port 2 refuses changes, as Windows may),
# its composite device with a value set before TrackHat, and an unrelated webcam.
#
#   pwsh -NoProfile -File installer/test-usb-power.ps1      (Windows CI runs it; also works on Linux)
#
# Exit 0 when every check passes. See docs/trackhat/USB-POWER.md.
$ErrorActionPreference = 'Stop'
$script = Join-Path $PSScriptRoot 'usb-power.ps1'
$work = Join-Path ([IO.Path]::GetTempPath()) ('usb-power-test-' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $work | Out-Null
$env:ProgramData = $work
$env:SystemRoot = $work                      # no pnputil here: the restart is logged as failed, not fatal

# the script, with the administrator check answered "yes"
$target = Join-Path $work 'usb-power.ps1'
(Get-Content -Raw $script) -replace '(?m)^function Is-Admin \{$', "function Is-Admin { return `$true }`nfunction Is-Admin-Real {" |
    Set-Content -Path $target

$enum = 'HKLM:\SYSTEM\CurrentControlSet\Enum'
$ids = @{
    if1 = 'USB\VID_1D6B&PID_0102&MI_00\6&1A2B3C&0&0000'    # camera interface, current port
    if2 = 'USB\VID_1D6B&PID_0102&MI_00\6&9F9F9F&0&0000'    # camera interface, old port (refuses)
    cd1 = 'USB\VID_1D6B&PID_0102\5&ABC&0&3'                # composite device, current port
    cd2 = 'USB\VID_1D6B&PID_0102\5&DEF&0&1'                # composite device, old port (refuses)
    cam = 'USB\VID_046D&PID_0825&MI_00\7&1&0&0000'         # someone's webcam: must not be touched
}
$global:DEVICES = @(
    [pscustomobject]@{ FriendlyName = 'TrackHat sensor'; Class = 'Camera'; InstanceId = $ids.if1; Status = 'OK' }
    [pscustomobject]@{ FriendlyName = 'TrackHat sensor'; Class = 'Camera'; InstanceId = $ids.if2; Status = 'Unknown' }
    [pscustomobject]@{ FriendlyName = 'USB Composite Device'; Class = 'USB'; InstanceId = $ids.cd1; Status = 'OK' }
    [pscustomobject]@{ FriendlyName = 'USB Composite Device'; Class = 'USB'; InstanceId = $ids.cd2; Status = 'Unknown' }
    [pscustomobject]@{ FriendlyName = 'Logitech Webcam'; Class = 'Camera'; InstanceId = $ids.cam; Status = 'OK' }
)
$global:PARENT = @{ $ids.if1 = $ids.cd1; $ids.if2 = $ids.cd2; $ids.cam = 'USB\VID_046D&PID_0825\6&2&0&1' }
$global:CIM = @(
    [pscustomobject]@{ InstanceName = $ids.cd1 + '_0'; Enable = $true }
    [pscustomobject]@{ InstanceName = $ids.cam + '_0'; Enable = $true }
)
$global:REG = @{}
$global:REG["$enum\$($ids.cd1)\Device Parameters"] = @{ EnhancedPowerManagementEnabled = 1 }
$global:REG["$enum\$($ids.cam)\Device Parameters"] = @{ SelectiveSuspendEnabled = 1 }

# fakes (functions win over cmdlets of the same name)
function norm([string]$p) { $p -replace '^Microsoft\.PowerShell\.Core\\Registry::HKEY_LOCAL_MACHINE', 'HKLM:' }
function is_reg([string]$p) { (norm $p) -like 'HKLM:*' }
function Get-PnpDevice { $global:DEVICES }
function Get-PnpDeviceProperty { param($InstanceId, $KeyName, $ErrorAction) [pscustomobject]@{ Data = $global:PARENT[$InstanceId] } }
function Get-CimInstance { $global:CIM }
function Set-CimInstance { param($InputObject, $Property, $ErrorAction) $InputObject.Enable = $Property.Enable }
function Join-Path { param([string]$Path, [string]$ChildPath) "$Path\$ChildPath" }
function Split-Path { param([string]$Path, [switch]$Leaf) ($Path -split '\\')[-1] }
function Test-Path { param([string]$Path) if (is_reg $Path) { $global:REG.ContainsKey((norm $Path)) } else { [IO.Directory]::Exists($Path) } }
function New-Item {
    param([string]$Path, [switch]$Force, $ItemType)
    if (-not (is_reg $Path)) { [IO.Directory]::CreateDirectory($Path) | Out-Null; return }
    $p = norm $Path
    if ($p -like "*$($ids.if2)*" -or $p -like "*$($ids.cd2)*") { throw "Requested registry access is not allowed." }
    $global:REG[$p] = @{}
    while ($p -match '\\') { $p = $p.Substring(0, $p.LastIndexOf('\')); if ($p -like 'HKLM:\SOFTWARE*' -and -not $global:REG.ContainsKey($p)) { $global:REG[$p] = @{} } }
}
function Get-ItemProperty { param([string]$Path, [string]$Name, $ErrorAction) $k = $global:REG[(norm $Path)]; if ($k -and $k.ContainsKey($Name)) { [pscustomobject]@{ $Name = $k[$Name] } } }
function New-ItemProperty { param([string]$Path, [string]$Name, $Value, $PropertyType, [switch]$Force) $global:REG[(norm $Path)][$Name] = $Value }
function Remove-ItemProperty { param([string]$Path, [string]$Name, $ErrorAction) $global:REG[(norm $Path)].Remove($Name) }
function Remove-Item { param([string]$Path, [switch]$Force, [switch]$Recurse, $ErrorAction) $global:REG.Remove((norm $Path)) }
function Get-ChildItem {
    param([string]$Path)
    $root = norm $Path
    $global:REG.Keys | Where-Object { $_ -like "$root\*" -and $_.Substring($root.Length + 1) -notmatch '\\' } |
        ForEach-Object { [pscustomobject]@{ PSPath = $_ } }
}

$fails = 0
function Check([string]$what, $actual, $expected) {
    if ("$actual" -eq "$expected") { Write-Host "  ok    $what" }
    else { Write-Host "  FAIL  $what : got '$actual', want '$expected'"; $script:fails++ }
}
function Val([string]$id, [string]$name) { $k = $global:REG["$enum\$id\Device Parameters"]; if ($k -and $k.ContainsKey($name)) { $k[$name] } else { 'absent' } }

Write-Host '== apply'
& $target | Out-Null
Check 'exit code (some nodes refused)' $LASTEXITCODE 4
foreach ($n in 'EnhancedPowerManagementEnabled', 'SelectiveSuspendEnabled', 'AllowIdleIrpInD3', 'DeviceSelectiveSuspended') {
    Check "interface $n" (Val $ids.if1 $n) 0
    Check "composite $n" (Val $ids.cd1 $n) 0
}
Check 'refused old port untouched' (Val $ids.cd2 'SelectiveSuspendEnabled') 'absent'
Check 'webcam untouched' (Val $ids.cam 'SelectiveSuspendEnabled') 1
Check 'checkbox off on the sensor' $global:CIM[0].Enable $false
Check 'checkbox untouched on the webcam' $global:CIM[1].Enable $true
Check 'backup of the value set before' $global:REG["HKLM:\SOFTWARE\TrackHat\UsbPower\$($ids.cd1 -replace '\\', '#')"]['EnhancedPowerManagementEnabled'] 1

Write-Host '== apply again (backups must keep the original values)'
& $target | Out-Null
Check 'backup still the original' $global:REG["HKLM:\SOFTWARE\TrackHat\UsbPower\$($ids.cd1 -replace '\\', '#')"]['EnhancedPowerManagementEnabled'] 1

Write-Host '== revert'
& $target -Revert | Out-Null
Check 'exit code' $LASTEXITCODE 0
Check 'value set before is back' (Val $ids.cd1 'EnhancedPowerManagementEnabled') 1
Check 'added value removed (composite)' (Val $ids.cd1 'SelectiveSuspendEnabled') 'absent'
Check 'added value removed (interface)' (Val $ids.if1 'AllowIdleIrpInD3') 'absent'
Check 'checkbox back on' $global:CIM[0].Enable $true
Check 'backups removed' $global:REG.ContainsKey('HKLM:\SOFTWARE\TrackHat\UsbPower') $false
Check 'webcam still untouched' (Val $ids.cam 'SelectiveSuspendEnabled') 1

Write-Host '== no sensor'
$global:DEVICES = @($global:DEVICES | Where-Object { $_.FriendlyName -notlike '*TrackHat*' -and $_.InstanceId -notlike '*1D6B*' })
& $target | Out-Null
Check 'exit code (none found)' $LASTEXITCODE 2

[IO.Directory]::Delete($work, $true)
if ($fails) { Write-Host "$fails check(s) failed"; exit 1 }
Write-Host 'all checks passed'
exit 0
