# Which Zephyr west workspace this repository builds against. Dot-source it:
#
#     . (Join-Path $PSScriptRoot 'workspace.ps1')
#     $workspace = Get-PmcWorkspace
#
# A workspace made from west.yml (`west init -m <this repository>`) holds this
# repository as its manifest repository, so the repository's parent is the
# workspace. Otherwise it is the stock location, $HOME/zephyrproject.
#
# THE SAME RULE, NOT A SIMILAR ONE, is in tools/pin_west.py and
# tools/test_flash0.sh, which cannot dot-source PowerShell. Change all three
# together: a tool that resolves a different workspace pins, tests or uploads
# against a tree that was not the one built.

function Get-PmcWorkspace {
    $repo = Split-Path -Parent $PSScriptRoot
    $parent = Split-Path -Parent $repo
    if (Test-Path (Join-Path $parent '.west')) { return $parent }
    return (Join-Path $HOME 'zephyrproject')
}
