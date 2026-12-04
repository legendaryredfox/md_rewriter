# md_rewriter: global plan

Linear order of work. Implements `docs/GLOBAL_SPEC.md`. Each step names its detail document. Mark a step done with the date; do not reorder without a reason written in the log.

## Phase A: software before hardware (this machine)

| # | Step | Detail | State |
|---|------|--------|-------|
| A1 | Review docs, KY research, existing firmware/app | `references/ky_technology/*.md` | done 2026-11-04 |
| A2 | KY gap analysis, chip tables | `docs/KY_SUPPORT.md` | done 2026-11-04 |
| A3 | CLI with tests | `docs/CLI.md`, `Software/tests/tst_cli` | done 2026-11-04 |
| A4 | Read-only bench suite | `docs/HWTEST.md` | done 2026-11-04 |
| A5 | Command sets AMD 5555h and Intel, probe, host model | `NEW_FIRMWARE_SPEC.md` NFW-15 | done 2026-11-04 |
| A6 | Code review of everything above | 10 findings, 8 fixed (top-boot erase, SST 3201/3202 removed, probe helper, dead code in `checkid`, app wording, CLI detect/JSON, hwtest SEGA check, `.gitignore` anchor), 1 checked and rejected (SST 6401B `30h`), 1 documented (Intel map is only checked against itself) | done 2026-11-04 |
| A7 | README (4 languages) and in-app help: CLI, new chips, bench suite | README features and tests sections in pt/ru/zh/en (CLI, KY chips, 8 MiB, `tst_cli`, `hwtest`); help section `cli` and KY chip note in en/pt_BR; all app tests pass (protocol 77, session 59, help 19, e2e 30, cli 10) | done 2026-11-10 |
| A8 | Commit in logical pieces, only when the owner asks | `874e7e6`, `d2e0b96`, `2b56488`, `5edd50a` pushed | done 2026-11-10 |

## Phase B: hardware arrives (needs the dumper, ST-Link, a logic analyzer)

Follow `docs/NEW_FIRMWARE_PLAN.md` steps 2 to 7 in order. Between steps run `tools/hwtest/hwtest.py nocart` and `cart` and keep the `report.md`. Order: backup of the 1.0 flash (step 2), timing (3), first run (4), checklist (5, rows 3d to 3f cover the KY chips), results (7). After every unconfirmed chip ID is seen on a real chip: fix the tables, mark confirmed.

## Phase C: firmware features that need carts

Goal: every cartridge handled by the reference repositories. The list of what exists and what is missing is `docs/CART_SUPPORT.md`; its section 4 is the order. One feature per commit, each with a host test first.

Folders: `firmware_1.1/` is the firmware for the current PCB (version string 1.1.0 always in the code); there is no `firmware_1.2/` (no revised PCB; the empty placeholder was removed on 2026-11-13).

## Phase D: hardware V1.1 (cancelled 2026-11-04, kept as a record)

The V1.0 findings are in `docs/HARDWARE_REVIEW.md`; the add-on board analysis that used to sit in `HARDWARE_ADDON.md` was dropped by the owner on 2026-11-04 and removed on 2026-11-13 (it stays in the git history).

1. ~~Create `hardware_new/` with a README that points to this plan.~~ **Cancelled 2026-11-04**: the owner dropped the PCB rework of this project; the scaffold (`hardware_new/`, empty KiCad project and the V1.0 netlist extraction) was deleted. Hardware ideas for Mega Drive carts moved to the sibling project `oscr_minimal` (`docs/melhorias-megadrive.md`, `docs/melhorias-megadrive-hardware.md`, board `16_bits` v. 1.2).
2. Spec for V1.1: one table per finding (H1 to H4, M2 to M6, L2, L3) with the exact part, value, net and footprint; pin map changes for L2/L3 listed against `MD.h`/`gpio.c`. File: `docs/HARDWARE_SPEC_V1.1.md`.
3. Recreate the schematic in KiCad (MCP tools) from the netlist, run ERC, then the PCB, run DRC, compare the netlist with V1.0 except for the planned changes.
4. Firmware pin map change in `firmware_1.1/` for L2/L3, host tests updated.
5. Gerbers, BOM and pick-and-place from KiCad; fab check (via size, 2 mm holes: L7).
6. Update `docs/HARDWARE_REVIEW.md` section 4 as items close.

Questions to answer at the start of phase D: which regulator and USB protection parts the owner prefers; whether the level buffer (L3) is wanted after the timing measurements of phase B; PCB fab constraints.

## Phase E: release

Publish app and firmware only after phase B passes (GLOBAL_SPEC section 6).

## Progress log

| Date | What |
|------|------|
| 2026-12-04 (release 1.3.1) | Owner's notes from using the app: the port list shows only USB serial ports (Linux listed 32 empty `/dev/ttyS*`; macOS hides the duplicate `tty.*`); Read ROM / Read save open with `rom.bin` / `save.srm` filled in, one filter per extension (`.bin`, `.md`, `.gen`; `.srm`, `.sav`) and a name typed without an extension gets the one of the chosen filter; after Read ROM the log shows the cartridge header (title, serial, region, controllers, declared ROM size, save memory, checksum) or says there is no header, and Write ROM shows the header of the file (`RomImage::describeHeader`); window and taskbar icon embedded (`Software/icon.qrc`, `setDesktopFileName`). First release with the window title without "EpicJoy" (d88504f) and the 2 MiB warning; Windows and macOS binaries not built: the CI workflow did not start (GitHub Actions locked on the account by a billing issue), so the release has Linux and firmware files only. pt_BR translation complete; all app tests pass |
| 2026-11-13 (release 1.3.0) | Step-by-step guide in four languages (`docs/guide/`: soldering, assembly, disassembly, firmware 1.1 over SWD, every bench test by GUI and CLI, the 2 MiB limit). Reference designs re-read: the KY / FlashKit cartridge board has a 74HC139 and no register, so flash cartridges hold 2 MiB of ROM (the upper 2 MiB is the save SRAM); register writes at `$A13000` and `$A130F1` changed nothing, the experimental command was removed. Release firmware 1.1.0 (30 112 B) flashed and tested on both flash cartridges (erase, write, verify, one pass). App 1.3.0 with all tests passing, `.deb` now includes the CLI. The owner reports the written cartridges were tested on a real Mega Drive. Open: SSF2 mapper read, power cut during a write, write buffer build, mask ROM write refusal, app warning for games above 2 MiB |
| 2026-11-13 (final 1.1 build, both cartridges) | Second cartridge type found (`017E1001` uniform, `017E1000` boot sectors, same CFI words): layout is never taken from ID or CFI (NFW-20, always 8 KiB steps) and `detect` shows the codes (`CHIPINFO`, NFW-21). Final build flashed over SWD (30 116 B, SHA-256 `12be6c8f…47d6`, backup of the previous image kept) after the link was traced to a loose GND pin on the header; `swd.sh` now retries dropped links (54 checks). With it: detect names both cartridges, erase 2M, `write-rom` Metal Gear and verify in one pass on each (91 to 93 s), dump SHA-256 `0c52b1e2…c646`. Open: any erase at or above 2 MiB times out on both flash cartridges, the 8M read repeats 4 MiB, Rolling Thunder 2 checksum reference, checklist 1, 2, 3b, 6, 10. `hwtest.py` no longer calls a blank image a mirror. `docs/HWTEST.md` has the details |
| 2026-11-13 (KY cartridge, NFW-20) | Third cartridge (owner's KY), same `FLASHID:017E` as the first S29GL064N. Erase 2M left 56 KiB programmed: it has eight 8 KiB boot sectors, the firmware assumed none from the ID. Metal Gear written after erasing the sectors by raw `0x2E`, verified, SHA-256 equal to the file. Fix NFW-20 in the source (layout unknown for the S29GL064N, 1.0 steps) with two new model chips; `check.sh` 213 and 218 checks, 0 failed; images rebuilt (flashed later the same day, see the next row). The 8M read repeats 4 MiB on both flash cartridges: open. `docs/HWTEST.md` has the details |
| 2026-11-13 (SWD session 1 and bench) | Chip on the unit is an STM32F103xE (0x414, 512 KiB), not the F103VB; `swd.sh` accepts both and backs up the whole flash (47 checks). Factory 1.0 backed up (SHA-256 `72022834…42a1`) and 1.1.0-test (polling) flashed over SWD. Bench with 1.1: nocart, Rolling Thunder 2 2M/8M reads identical to 1.0, S29GL064N erase 2M 6.3 s and **write in one pass, verified**, write over data without erase gives `WRITE TIMEOUT`. Open: 8M read repeats 4 MiB on this cartridge, control and write-buffer builds, checklist 1, 2, 6, 10. `hwtest.py` mirror check relaxed for flash carts. Details: `docs/HWTEST.md`. Firmware 1.1 stays labelled untested on hardware for everything not listed there |
| 2026-11-13 (SWD session prepared) | ST-Link not installed yet. `docs/SWD_SESSION.md` (runbook), `tools/swd/swd.sh` (probe, backup, flash, restore, build with safety checks) and `tools/swd/test-swd.sh` (37 checks with stub tools); both 1.1 images built (polling, and `-DFLASH_POLL=0` as control); `hwtest.py` gains `--expect-fw` and `--rom-size 8M`. Nothing flashed. |
| 2026-11-13 (bench, flash cartridge) | First write on hardware, S29GL064N cartridge, firmware 1.0: Metal Gear 2 MiB written and read back identical (SHA-256, `compare`, `verify`). Two findings fixed: the firmware drops bytes sent right after `detect` (app holds 250 ms; NFW-19 written, not applied) and firmware 1.0 programs only every other word on this chip (`tools/repair-write-fw10.py`, 8 passes). Firmware 1.1 still not flashed. Details in `docs/HWTEST.md`. |
| 2026-11-13 (bench, cartridge) | Original Rolling Thunder 2, read only (no writes on this cartridge, owner's rule): 1M and 2M reads identical, mirror confirmed, header checksum mismatch left open pending a reference dump. `hwtest.py` gained `analyze_rom` (mirror, checksum, uniform blocks), `host` phase 9/9. Details in `docs/HWTEST.md`. |
| 2026-11-13 (bench) | First unit on the bench, factory firmware 1.0, USB only, slot empty: `hwtest.py host` 7/7, `nocart` 11/11. Finding: a connect right after `detect` is ignored by firmware 1.0 (CLI now retries once; `hwtest.py` pauses 0.3 s). Finding: no USB firmware update possible (CDC only, F103 ROM bootloader is UART only), so firmware 1.1 needs SWD. Details in `docs/HWTEST.md`, "Bench results". Firmware 1.1 still not flashed. |
| 2026-11-13 | Full review of code and docs. Fixed: chip capacity moved into the chip table, GUI pre-flash message showed the raw `FLASHID:` line, `--timeout` error text, `1E` erase code above 5 (NFW-18), pt_BR strings of the pre-flash check, README 4 MiB text and the missing ru/zh sentence, stale lines in GLOBAL_SPEC and HARDWARE_ADDON. |
| 2026-11-10 (later still) | `CART_SUPPORT.md` section 4 item 4: SSF2 and Extended SSF2 read through `3A` (NFW-17), CLI only. Sharp LH28F320BJE and Toshiba TC58FVT160F looked up and **not** implemented (owner decision). Lock-on and SVP check still open. |
| 2026-11-10 (later) | Phase C, `CART_SUPPORT.md` section 4 item 2: CFI query for unknown chips in `firmware_1.1` (NFW-16), host checks 190/195, app message, `tst_session` 62. Information only. |
| 2026-11-10 | A7 done: README and in-app help describe the CLI, KY/FlashKit chips, 8 MiB writes and the read-only bench suite. Phase B and C still wait for hardware; phase D cancelled. |
| 2026-11-04 (later) | Code review done and applied (10 findings: 8 fixed, 1 rejected, 1 documented); firmware 1.1 in `firmware_1.1/`, 1.2 reserved in `firmware_1.2/`; pushed to `origin/main` (`23eb863`). PCB rework **cancelled**, `hardware_new/` deleted; Mega Drive hardware ideas moved to `oscr_minimal` (board `16_bits` v. 1.2, D87 there). Still untested on hardware: chip IDs, the Intel 28F400 block map, the 5555h flow; the host model uses the same tables. |
| 2026-11-04 | Phase A1 to A6 done (host checks 174/179 after the review fixes). Owner decisions: KiCad for V1.1, scope H1-H4, M2-M6, L2, L3; hardware work postponed; firmware KY command sets are the top priority. |
