# The west manifest

`west.yml` at the top of this repository names every repository the firmware
is built from, each pinned to a full 40-character commit hash (SHA, the Secure
Hash Algorithm digest git names commits by). Zephyr is one of those projects,
not the manifest repository, so this repository's own history records which
Zephyr it was built against.

## Why exact commits

The README already said "Zephyr 4.5.99", and that names nothing: 4.5.99 is
every commit on Zephyr's main branch between the 4.5.0 release and the next
version bump. The one built here is 2,961 commits past 4.5.0. The firmware depends on an HTTP
(Hypertext Transfer Protocol) server Zephyr marks experimental and on Kconfig
symbols that moved recently, so a tree a few weeks either side can fail to
build, or build and behave differently.

Two shorter manifests were rejected, each for a specific way it lets the tree
move:

- **A branch or tag as `revision`.** `west update` follows it, so the tree
  changes under a manifest whose text did not.
- **Zephyr at a SHA with `import: true`.** That is exact today, because
  Zephyr's own `west.yml` pins its modules by SHA. But the module list and
  every module pin are then read from a file in another repository, and they
  change on the day someone bumps the Zephyr SHA, without one line of this
  repository's diff showing it. Listing each module here puts every change in
  the diff of the commit that made it.

All 83 projects Zephyr's manifest names are listed, including the 13 the
default group filter skips (BabbleSim and `tflite-micro`). The list was not
narrowed to the modules this firmware uses: `zephyr_modules.txt` in the build
directory lists 67 modules for the application and the same 67 for MCUboot,
and
removing one could silently turn a Kconfig option off rather than fail the
build. Narrowing it would have to be proved by a build in a workspace that
holds only the narrowed set.

## A new workspace from this manifest

```powershell
west init -m https://github.com/NoahChristian/Portenta_Machine_Control_Explorer pmc-ws
cd pmc-ws
west update
```

This repository lands at `pmc-ws/Portenta_Machine_Control_Explorer`, Zephyr
at `pmc-ws/zephyr`. `tools/build.ps1` takes the repository's parent as the
workspace when that parent holds `.west`, and falls back to
`$HOME/zephyrproject` otherwise. It still expects a Python virtual environment
at `<workspace>/.venv` holding west, CMake and Ninja, and the Zephyr SDK
(software development kit) 1.0.1 at `$HOME/zephyr-sdk-1.0.1`. Only the Arm
toolchain is needed, and west installs it:

```powershell
$env:PATH = "<workspace>/.venv/Scripts;$env:PATH"
west sdk install --version 1.0.1 -t arm-zephyr-eabi -d $HOME/zephyr-sdk-1.0.1
```

The PATH line is not optional. CMake lives only in the virtual environment,
and without it `west sdk install` stops at "CMake is not installed or cannot
be found" before downloading anything. On Windows it then reports the host
tools as skipped; the build does not need them. Measured 2026-12-07: a 76 MB
download, 814 MB installed, and `arm-zephyr-eabi-gcc` reporting 14.3.0.

`tools/ota.ps1` and `tools/test_flash0.sh` still look only in
`$HOME/zephyrproject`.

## Moving to a newer Zephyr

The pins come from a workspace, never from typing:

```powershell
cd <workspace>/zephyr; git checkout <new commit>; west update
pwsh tools/build.ps1 -Pristine      # and measure it
python tools/pin_west.py            # rewrites west.yml
python tools/pin_west.py --check    # exit 1 if west.yml and the workspace differ
```

`pin_west.py` refuses a workspace that `west compare` reports as differing
from its own manifest (local edits, or a checkout at another commit), because
then no SHA in the output names what was built. It also refuses a Zephyr
commit on no remote branch, which `west update` could not fetch anywhere else.
Module SHAs are not tested for reachability: west fetched each one from its URL
by SHA, and module clones have no remote-tracking branches to test against,
only `refs/heads/manifest-rev`.

## How the first version was checked (2026-12-07)

- Generated from the bench workspace with `west compare` empty: no local edits
  and no project off its manifest revision. Zephyr at
  `v4.5.0-2961-g7cd4b562b30a`, on `origin/main`.
- All 83 `revision:` lines matched as 40 lowercase hex digits.
- A scratch workspace was made with `west init -l` from this file alone. Its
  `west list --all` (name, path, revision, URL) was identical to the bench
  workspace's for all 83 projects, with Zephyr's SHA taken from its checkout.
- `--check` was shown to fire: one hex digit of one SHA changed, exit 1;
  restored, exit 0.
- `tools/build.ps1 -Pristine` built the application in the bench workspace
  with `west.yml` in place: `zephyr.signed.bin` 1,156,859 bytes, 73.55% of
  slot0. MCUboot was not rebuilt.

**Not done:** `west update` and a build in a fresh workspace from this
manifest. The check above proves the manifest selects the same commits as the
workspace that builds, not that a clone from scratch builds.
