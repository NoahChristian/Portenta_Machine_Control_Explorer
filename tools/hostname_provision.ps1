<#
.SYNOPSIS
    Give this board its own mDNS name, stored in NVS, once per board.

.DESCRIPTION
    Every image answers to portentaexplorer.local by default, so two boards on
    one network collide. This stores a name in the board's kvs NVS partition,
    beside the WiFi credentials and the write token, where it survives every
    firmware update. The board answers to it at once, with no reboot.

    The host tools find the board over serial by its fixed project line, not
    by its hostname, so a renamed board is still found. Over the network they
    use $env:PMC_HOST when it is set, and the compiled default otherwise:
    after renaming a board, set $env:PMC_HOST to its new name.

.PARAMETER Name
    The hostname, without .local: 1 to 63 of a-z, 0-9 and '-', not starting or
    ending with '-'. The board applies the same rule (app/src/hostname_rule.c).

.PARAMETER Clear
    Forget the stored name; the board answers to the compiled default again.

.PARAMETER Port
    Serial port of the Zephyr shell. Auto-detected if omitted.

.EXAMPLE
    pwsh tools/hostname_provision.ps1 -Name pmc-line2
    pwsh tools/hostname_provision.ps1 -Clear
#>
[CmdletBinding()]
param(
    [string]$Name,
    [switch]$Clear,
    [string]$Port
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'pmcshell.ps1')

if ($Clear -eq [bool]$Name) {
    throw 'pass -Name <hostname> or -Clear, one of the two'
}
# The board's rule, checked here too so a bad name is refused before it goes
# over the cable. -cmatch, because PowerShell's -match ignores case.
if ($Name -and -not ($Name.Length -le 63 -and
        $Name -cmatch '^[a-z0-9]([a-z0-9-]*[a-z0-9])?$')) {
    throw "'$Name' is not a hostname the board accepts: 1..63 of a-z, 0-9 and '-', not starting or ending with '-'"
}

$Port = Find-PmcPort -Preferred $Port
if (-not $Port) {
    throw @"
No port answered as this project's firmware.

Every serial port was asked ``mdnsname`` and none replied "portentaexplorer".
Either the board is not running this firmware, or it is in the bootloader.
"@
}
Write-Host "port         $Port"

$cmd = if ($Clear) { 'mdnsname clear' } else { "mdnsname set $Name" }
Write-Host "==> $cmd" -ForegroundColor Cyan
Invoke-ZShell -Port $Port -Cmd $cmd | Write-Host

Write-Host '==> state' -ForegroundColor Cyan
$state = Invoke-ZShell -Port $Port -Cmd 'mdnsname'
$state | Write-Host

# THE BOARD'S OWN READBACK IS THE CHECK, not the reply to the set.
$want = if ($Clear) { 'compiled default' } else { [regex]::Escape($Name) + '\s+\(provisioned in NVS\)' }
if ($state -notmatch "hostname\s+.*$want") {
    throw "the board did not confirm the change; it replied:`n$state"
}

Write-Host ''
if ($Clear) {
    Write-Host 'Answers to the compiled default again. Clear $env:PMC_HOST if it is set.' -ForegroundColor Yellow
} else {
    Write-Host "Answers to $Name.local now. For the other tools in this shell:" -ForegroundColor Yellow
    Write-Host "    `$env:PMC_HOST = '$Name'" -ForegroundColor Yellow
}
