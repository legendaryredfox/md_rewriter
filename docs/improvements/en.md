# md_rewriter: what is improved over the original

**Languages:** [English](en.md) · [Português (Brasil)](pt-BR.md) · [Русский](ru.md) · [简体中文](zh-Hans.md) · [हिन्दी](hi.md) · [اردو](ur.md)

The original project (`Epicjoy/md_rewriter`, published 2025-10-10) had the board design, firmware 1.0 (Keil / CubeMX), a Qt application, little documentation and no tests. This project (2026-10-31 to 2026-11-14) keeps the board, the licence and the factory behaviour, and improves everything around and inside it.

How to read the marks:

- **✔** tested on the first unit (2026-11-13): the board, one original cartridge (read only) and two S29GL064N flash cartridges, one of them a KY. Results: `docs/HWTEST.md`.
- **◇** in the code and passes the PC tests against a chip model, **never run on a chip**.
- No mark: not about hardware (documentation, tools, tests).

## 1. Application (Qt 6)

| Original | Now |
|----------|-----|
| One 800-line window class; protocol, serial port and screen mixed | Layers: protocol, device session, stream parser, ROM image, verifier, chip table, interface. The window and the command line use the same session |
| ROM files of exactly 512 K, 1 M, 2 M, 3 M or 4 M | ROM of any even size up to 4 MiB; `.smd` files converted; header warnings (✔ up to 2 MiB); 8 MiB reads and writes with firmware 1.1 (◇) |
| No check after writing | The cartridge is read back and compared after every write, on by default (✔) |
| The flash chip is not named | Chip name from `FLASHID`; warning when firmware 1.0 meets an unlisted chip; query of unknown chips by CFI (◇, information only) |
| Operations run until they finish | Cancel button for reads and writes, confirmation before every destructive operation, warning before writing or erasing above 2 MiB on KY / FlashKit cartridges (✔) |
| Short or fragmented replies, a pulled cable or a busy port are not handled | All of these are handled and tested; the session holds 250 ms after `detect` because firmware 1.0 discards the bytes that arrive in that time (✔) |
| No help | Built-in user guide (**F1**): recipes, what every log message means, troubleshooting, with search; Portuguese and English |
| Fixed look | Follows the system theme, light or dark |
| Linux build by hand | `tools/build.sh`, `.deb` package (`tools/package-deb.sh`), desktop entry and udev rules; instructions for Windows and macOS packages |

## 2. Command line (new)

`mdrewriter-cli` runs the same session as the application, for scripts and AI agents (`docs/CLI.md`):

- `--json` output, fixed exit codes (0 ok, 1 failed, 2 usage, 3 no device, 4 needs `--yes`, 5 file error).
- Anything that changes the cartridge needs `--yes`; `--dry-run` checks arguments and files without opening the port.
- Files are checked before the port is opened; output files are written atomically and never overwritten without `--yes`.
- `write-rom` checks the chip first and refuses what it knows will fail.
- Tries `connect` a second time, because firmware 1.0 ignores the first one after the port is reopened (✔).

## 3. Firmware 1.1 (new, `firmware_1.1/`)

| Original (1.0) | Now |
|----------------|-----|
| Keil / CubeMX project only | GCC and a `Makefile`; builds with `make`; the old code stays frozen in `legacy_firmware/` with only the review fixes (bounds, `volatile`, bounded waits, no warnings) |
| S29GL064N: programs only every other word, half of the cartridge stays blank | DQ7 polling after every programmed word: correct write in **one pass**, 2 MiB in about 79 s (✔) |
| Erase of 64 KiB at once | Erase in 8 KiB steps below 64 KiB, because the KY cartridge has eight 8 KiB sectors at the start and a 64 KiB erase left 56,544 bytes dirty (✔) |
| Few chips | Names the S29GL064N itself (✔); adds SST39VF6401B / 6402B, M29W320, MX29LV320 and MX29L3211 (◇), a second command set (AMD `5555h/2AAAh` unlock) and an Intel / Sharp one (◇) |
| ROM reads up to 4 MiB | Reads of 8 MiB, writes of up to 8 MiB, `50h` block erase for SST39VF320x, SSF2 bank-switched read, CFI query (all ◇) |
| Does not announce itself | `FWVER:` announces the version, so the application offers 8 MiB only when it is safe |
| An erase that ends between two status reads could fail | Fixed (the PC model found the DQ5 bug) |
| Optional write-buffer programming | Added, **off** by default (◇) |

Firmware 1.1.0 is 30,112 bytes and is published in the release. **Updating needs an ST-Link V2 on the SWD pads: the board has no USB update** (✔).

## 4. Tests and quality

- About 150 automated application tests: units (protocol, sizes, parser, comparison), integration against a **simulated firmware** (fragmented replies, failures, cancel), the command line, the built-in guide (messages and keys it quotes must exist) and end to end (real window, real serial port in a pseudo-terminal; Linux).
- Firmware tests on the PC: the **real `MD.c`** compiled against a flash chip model (hundreds of checks), in both polling modes, plus `check.sh` (compiler warnings and `cppcheck`).
- Read-only bench suite `tools/hwtest/hwtest.py`: a whitelist of read commands, refuses `--yes`, records hashes and times.
- Every bench finding became a document and a test.

## 5. Tools (new)

| Tool | What it does |
|------|--------------|
| `tools/swd/swd.sh` | backup, write and verify the firmware over SWD, with retries for a dropping link; always demands a read-back |
| `tools/repair-write-fw10.py` | repairs a cartridge written by firmware 1.0: writes only the missing words, repeats until the read-back equals the file, never erases |
| `tools/hwtest/hwtest.py` | read-only bench tests (`host`, `nocart`, `cart`) |
| `tools/build.sh`, `tools/package-deb.sh`, `tools/check-firmware.sh` | build, package and check |

## 6. Documentation (new)

- README and the step-by-step guide (from the box to the first game: soldering, assembly, firmware 1.1, tests, the 2 MiB limit) in **six languages**: Portuguese, English, Russian, Chinese, Hindi and Urdu.
- How to wire the ST-Link V2 to the SWD pads, with the pin map of the original ST-Link and of the USB clones.
- `docs/`: protocol (`PROTOCOL.md`), command line (`CLI.md`), specification and plan, cartridge support matrix (`CART_SUPPORT.md`), KY notes (`KY_SUPPORT.md`), PCB review (`HARDWARE_REVIEW.md`), bench results (`HWTEST.md`) and the SWD session runbook (`SWD_SESSION.md`).
- MIT licence.

## 7. What was learned on the real unit (new knowledge)

- The chip of the first unit is an **STM32F103xE** (512 KiB), not the F103VB of the project files; the factory firmware has no read protection and can be backed up.
- **There is no USB update** (plain CDC, no DFU): SWD is required.
- Firmware 1.0 ignores a `connect` right after the port is reopened, discards bytes for 100 ms after `detect` and programs only every other word on the S29GL064N.
- Neither autoselect nor CFI tells the sector layouts apart (same ID `017E` on both cartridges), so ID and CFI are used as information only.
- **Flash cartridges of the KY / FlashKit family hold at most 2 MiB**: their address decoder (74HC139) selects the flash only below 2 MiB and the save SRAM above. It is how the cartridge is built, not the dumper (✔, with experiments).
- PCB V1.0 review: the main defect is the missing 5.1 kΩ resistors on the USB-C (use a USB-A to USB-C cable), plus wrong metadata, a stale BOM, unlabelled SWD pads with no NRST and no ESD protection. A rework of the PCB was cancelled; the hardware ideas went to the sister project `oscr_minimal`.
- Cartridges written with firmware 1.1 ran on a real Mega Drive (✔).

## 8. What did not change, and what is still open

- The board is the same V1.0: no PCB fix was made.
- Most extra chips and mappers (◇) have never run on hardware. Lock-on, Open EverDrive, EverDrive v2, Magistr-16, MX26L6420, SVP, Sharp LH28F320BJE and Toshiba TC58FVT160F are not implemented (the last two were declined for lack of confirmed datasheet data); see `docs/CART_SUPPORT.md`.
- Not tested: write-buffer programming, writing the save on a flash cartridge, a power cut or unplugging during a write, chips of other brands.
- Writing or erasing above 2 MiB works only on cartridges without the FlashKit decoder.
- The interface is in English and Portuguese; the Chinese interface of the original was not carried over.
