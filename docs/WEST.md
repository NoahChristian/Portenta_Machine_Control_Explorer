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

## Eight projects, not 83

The manifest lists Zephyr, the six modules the two builds compile from, and
the HtmlTpl engine, `Arduino_HTTP_HTML`. Zephyr's own manifest names 83 projects,
and `west update` against all of them clones about 80 repositories for one
STM32H7 board.

| Project | Why |
|---|---|
| `zephyr` | the kernel |
| `cmsis_6` | Cortex-M core headers |
| `hal_stm32` | the STM32H7 HAL (hardware abstraction layer) |
| `hal_infineon` | the WiFi module's driver, and its blobs |
| `littlefs` | the file system |
| `zcbor` | mcumgr's CBOR (Concise Binary Object Representation) encoding |
| `mcuboot` | the bootloader, and the image format the application links against |
| `Arduino_HTTP_HTML` | the HtmlTpl engine, compiled into the application |

`MODULES` in `tools/pin_west.py` is that list, and the generator writes only
these. The engine is pinned to the checkout the build compiles from (the
`HTMLTPL_DIR` default, beside this repository), under the same refusals as
Zephyr: no local edits, and a commit some remote branch holds.

### How the list was found, and proved (2026-12-12)

**Found** from `compile_commands.json` in `build/app` and `build/mcuboot`: a
project counts as used when any compiled source or include path lies under
it. The application touches the six modules above; MCUboot touches only
`cmsis_6`, `hal_stm32` and `mcuboot`. No `mbedtls`, `tf-psa-crypto` or
`cmsis`: MCUboot's ECDSA (Elliptic Curve Digital Signature Algorithm) P-256
check here uses the TinyCrypt copy in its own `ext/`.

**Proved** by a build, because a compile command cannot show a module whose
only effect is through Kconfig, and removing one removes its Kconfig with it.
A scratch workspace was made with `west init -l` from the new `west.yml`
alone, then `west update` and `west blobs fetch hal_infineon`. It held exactly
those 8 projects. `tools/build.ps1 -Pristine -Mcuboot` was run in it and in
the bench workspace (all 83), from the same commit, and the results compared:

- **MCUboot `zephyr.bin`: byte-identical**, 42,236 bytes.
- **Application `zephyr.bin`: 1,156,944 bytes against 1,156,948**, and every
  defined symbol the same size. The only differing string is the build time.
  The 4 bytes are the linker's string merging: the scratch build ran at
  08:07:03, so a separate `"03"` literal elsewhere in the image was folded into
  the tail of that time string, saving 3 bytes plus 1 of alignment.
- **`.config`**, after dropping the `CONFIG_ZEPHYR_*_MODULE` presence lines
  and the per-module menu comments: the bench build alone sets
  `CONFIG_HAS_SEGGER_RTT=y` (the board supports SEGGER's Real-Time Transfer,
  and `USE_SEGGER_RTT` is off in both), `CONFIG_MBEDTLS_VERSION_4_x=y`, `CONFIG_TF_PSA_CRYPTO_MODULE_DIR`,
  and in MCUboot `CONFIG_MBEDTLS_PROMPTLESS=y`. Nothing was compiled from any
  of them, which the identical symbol sizes show.

Adding to this list, or trimming it, needs the same proof again.

### On Linux, and why its image is 40 bytes shorter (2026-12-12)

A workspace made from this `west.yml` on Ubuntu 22.04 under WSL (Windows
Subsystem for Linux), with Python 3.12, built both halves with
`pwsh tools/build.ps1 -Pristine -Mcuboot`, showing the same two warnings as
the Windows build. MCUboot is not comparable, because it was signed with a
throwaway key. The application came out at 1,156,908 bytes against 1,156,948
on Windows, with every defined symbol the same size; all 40 bytes are in
`rodata`.

They are line endings. The WiFi module's NVRAM (non-volatile settings) text,
`whd-expansion/.../COMPONENT_MURATA-1DX/cyw94343cy8cmod.txt` in
`hal_infineon`, is compiled into the image as a string. It is LF in git, and
Git for Windows' default `core.autocrlf=true` checks it out as CRLF in every
module of a Windows workspace, which this repository's `.gitattributes`
cannot reach. So a Windows build carries one extra byte per line, 40 lines.
Every image measured on the board so far was a Windows build, so the driver
reads the CRLF form; the LF form, which a Linux build or CI produces, has
not yet run on hardware.

Two things that cost a run each on WSL:

- **Python 3.12 or newer.** Ubuntu 22.04 ships 3.10, and Zephyr's CMake stops
  with "Could NOT find Python3 ... Required is at least version 3.12".
- **WSL appends the Windows PATH**, and CMake treats every `.../bin` on PATH as
  an install prefix. With `C:\Users\<you>\bin` on it, `west sdk install`
  reported the **Windows** SDK under `/mnt/c/...` as already installed and then
  failed to run its `setup.sh`. Remove the `/mnt/` entries from PATH first.

## A new workspace from this manifest

```powershell
python -m venv pmc-ws/.venv                 # Python 3.12 is what was measured
$env:PATH = "$PWD/pmc-ws/.venv/Scripts;$env:PATH"
pip install west
west init -m https://github.com/NoahChristian/Portenta_Machine_Control_Explorer pmc-ws
cd pmc-ws
west update
west packages pip --install
pip install cmake==4.4.5 ninja==1.13.2
pip install smpmgr==0.20.2                  # only for tools/ota.ps1
west blobs fetch hal_infineon
```

`west update` does not fetch binary blobs. The Portenta's WiFi module, a
Murata 1DX built on the Infineon 4343W, needs its firmware and regulatory
(CLM, country locale matrix) files from `hal_infineon`. Without them CMake
stops in `whd-expansion/CMakeLists.txt` with "file SIZE requested of path that
is not readable". Each blob is checked against a SHA-256 hash in the pinned
`hal_infineon` commit, so the blobs are pinned exactly like the source.

`west packages pip --install` installs Zephyr's Python requirements, which do
**not** include CMake or Ninja; the `pip install cmake` line does. Without
it `tools/build.ps1` stops and says which one is missing. `west update` puts
`Arduino_HTTP_HTML` in the workspace root, which is beside this repository,
where the build looks for it.

This repository lands at `pmc-ws/Portenta_Machine_Control_Explorer`, Zephyr
at `pmc-ws/zephyr`. Every tool here takes the repository's parent as the
workspace when that parent holds `.west`, and falls back to
`$HOME/zephyrproject` otherwise: `tools/workspace.ps1` for `build.ps1` and
`ota.ps1`, with the same rule repeated in `pin_west.py` and `test_flash0.sh`.
The build expects a Python virtual environment at `<workspace>/.venv` holding
west, CMake and Ninja, and the Zephyr SDK (software development kit) 1.0.1 at
`$HOME/zephyr-sdk-1.0.1`. Only the Arm toolchain is needed, and west installs
it:

```powershell
$env:PATH = "<workspace>/.venv/Scripts;$env:PATH"
west sdk install --version 1.0.1 -t arm-zephyr-eabi -d $HOME/zephyr-sdk-1.0.1
```

The PATH line is not optional. CMake lives only in the virtual environment,
and without it `west sdk install` stops at "CMake is not installed or cannot
be found" before downloading anything. On Windows it then reports the host
tools as skipped; the build does not need them. Measured 2026-12-07: a 76 MB
download, 814 MB installed, and `arm-zephyr-eabi-gcc` reporting 14.3.0.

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

### From scratch, the same day

A new workspace was made from the published repository by the steps above,
with Python 3.12, and `tools/build.ps1 -Pristine` built it. What it found:

- **Every project at its pin.** `west compare` was empty, and each project's
  `HEAD` equaled its `revision:`, with 0 mismatches.
- **Two steps were missing from every document here**, and both are above
  now. CMake and Ninja: Zephyr's requirements do not install them, and west
  said only "CMake is not installed or cannot be found", so `build.ps1` now
  checks for both itself and prints the install line. The Infineon blobs:
  `west update` does not fetch them. `west blobs fetch hal_infineon` fetched
  87, all matching their hashes, with no license prompt.
- **The image matched the bench build except for the boot banner.** Both used
  repository commit `acee802` and `Arduino_HTTP_HTML` `38d54ae` (v0.11.0).
  `zephyr.bin` came out 28 bytes shorter: 1,156,680 against 1,156,708. A
  string-by-string diff of the two images found the build time, pointer
  bytes moved by the shift, and one real difference. The banner carried only
  the 12-digit abbreviated hash instead of `v4.5.0-2961-g7cd4b562b30a`,
  because the test cloned with `--depth=1`, which fetches no tags, so
  `git describe` had nothing to describe the commit from. A plain `west update` fetches tags. The test used the shallow clone
  only to save time.
- **Three compiler warnings**, two "Macro is deprecated" in `app/src/temp.c`
  and an unused variable in Zephyr's `drivers/sdhc/sdhc_stm32.c`. Both come
  from source that is identical in the two workspaces.

**Not done:** MCUboot built from scratch, and a from-scratch build on a
machine other than this one. The repository, Zephyr, every module and
`Arduino_HTTP_HTML` came from GitHub; the SDK and the signing key were the
ones already on this machine.
