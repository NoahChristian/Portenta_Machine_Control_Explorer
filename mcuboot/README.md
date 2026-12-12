# MCUboot for this board

The bootloader's configuration, and the one step it needs from you: a signing
key of your own. Why each setting is what it is, and how the update path
works, is in [docs/OTA.md](../docs/OTA.md).

| File | What it is |
|---|---|
| `pmc.conf` | Kconfig for MCUboot. Carries a fail-closed placeholder for the key path |
| `pmc.overlay` | the flash map, from the same `pmc-partitions.dtsi` the application uses |
| `pmc-key.conf.example` | template for `pmc-key.conf`, which names your key |
| `pmc-key.conf` | yours, gitignored, never committed |

## Your signing key

No key ships with this repository, and none should. Whoever holds the private
key can sign images your bootloader will run, so it is yours to generate and
to keep.

1. **Generate it**, somewhere outside every git repository. `imgtool` is
   already installed if the application builds, because the build signs with
   it:

   ```
   imgtool keygen -k <key-dir>/pmc-explorer-ec-p256.pem -t ecdsa-p256
   ```

   ECDSA (Elliptic Curve Digital Signature Algorithm) P-256, because
   `pmc.conf` selects it.

2. **Point both halves at it.** The bootloader verifies with it and the
   application build signs with it, so both must name the same file:

   ```
   cp mcuboot/pmc-key.conf.example     mcuboot/pmc-key.conf
   cp app/mcuboot-key.conf.example     app/mcuboot-key.conf
   ```

   then set the absolute path, with forward slashes, in each:

   ```
   CONFIG_BOOT_SIGNATURE_KEY_FILE="<key-dir>/pmc-explorer-ec-p256.pem"      # mcuboot/pmc-key.conf
   CONFIG_MCUBOOT_SIGNATURE_KEY_FILE="<key-dir>/pmc-explorer-ec-p256.pem"   # app/mcuboot-key.conf
   ```

   Both files are gitignored, because each holds a path on your machine.

3. **Build and install** the bootloader, once per board. Double-tap RESET
   first, so the board enumerates as an Arduino DFU (Device Firmware Upgrade)
   device:

   ```
   pwsh tools/build.ps1 -Mcuboot
   pwsh tools/install_mcuboot.ps1
   ```

   The installer writes only to a board named in `tools/bench.local.ps1`
   (copy it from `bench.local.ps1.example`). Run it once without that file
   and it prints the serial it found and writes nothing.

4. **Back the key up.** Lose it and no later image can be signed for a board
   already carrying this bootloader; the way back is reinstalling MCUboot over
   double-tap RESET.

## Why a missing key fails the build

`pmc.conf` sets the key path to a file that does not exist, and
`pmc-key.conf`, listed after it on the command line, overrides it. Without
`pmc-key.conf` the build stops with "missing and no known rule to make it".

Falling back is the failure being prevented. MCUboot's default ECDSA P-256 key,
`root-ec-p256.pem`, is committed in the MCUboot repository, so it is public: a
bootloader built with it runs an image anyone can sign. `tools/pre-commit`
refuses a `pmc.conf` that loses the placeholder.
