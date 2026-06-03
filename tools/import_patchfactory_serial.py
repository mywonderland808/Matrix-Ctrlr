#!/usr/bin/env python3
"""Load PatchFactory_BANK2..9 onto bankstick via USB serial (hostlink protocol).

Firmware: hostlink.ino linked, Serial @ 115200.

Default workflow (banks 2-9, no prior FORMAT required):
  python3 tools/import_patchfactory_serial.py
  # Or: python3 tools/import_patchfactory_serial.py --port /dev/ttyACM0

  Each VOICE packet writes Matrix tone (bytes 8..133), factory name (bytes 0..7),
  and standard controller metadata (arp, seq, unison, layout markers) per patch.

Optional on the controller (maintenance only):
  Shift+KEY3 (Bnk) — re-init all banks with BNKx:yz names and default tones
  Shift+KEY4 (Fac) — ROM catalog names on banks 2-9 only; tones unchanged
  Shift+KEY5 (Glob) — internal EEPROM system config + master parameters

Protocol: MC + cmd + bank + patch + len + payload + XOR checksum.
  Replies: OK or ERR <reason>
  Commands: PING 0x00, TONE 0x01, VOICE 0x02, BEGIN 0x10, END 0x11, CANCEL 0x12

Does not use MIDI; does not link PatchFactory_BANK* PROGMEM in firmware.
"""

from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path
from typing import Iterable, List, Sequence

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))

from matrix_sysex_codec import (  # noqa: E402
    VOICE_BYTES,
    load_voice_dumps_from_syx,
    parse_factory_bank,
    require_voice_bank,
)
from serial_port import open_serial_port  # noqa: E402

HOSTLINK_PAYLOAD_VOICE = 134
HOSTLINK_MAGIC = b"MC"
HOSTLINK_CMD_PING = 0x00
HOSTLINK_CMD_TONE = 0x01
HOSTLINK_CMD_VOICE = 0x02
HOSTLINK_CMD_BEGIN = 0x10
HOSTLINK_CMD_END = 0x11
HOSTLINK_CMD_CANCEL = 0x12

# Per-patch ACK wait; each VOICE does two bankstick writePage calls (can exceed 8s on I2C).
HOSTLINK_DEFAULT_PATCH_TIMEOUT_S = 12.0


def detect_default_serial_port() -> str:
    """Pick a likely Matrix Ctrlr USB port (pyserial required)."""
    try:
        from serial.tools import list_ports  # type: ignore
    except ImportError as exc:
        raise SystemExit(
            "pyserial is required for port auto-detect. "
            "Install it or pass --port. See tools/HOST_PACKAGES.md"
        ) from exc

    ranked: list[tuple[int, str]] = []
    for entry in list_ports.comports():
        device = entry.device
        label = f"{entry.description or ''} {entry.manufacturer or ''}".lower()
        rank = 10
        if sys.platform == "darwin" and "/dev/cu." in device:
            rank = 0
        elif "acm" in device.lower() or "usbmodem" in device.lower():
            rank = 2
        if "mega" in label:
            rank -= 5
        elif "arduino" in label:
            rank -= 2
        ranked.append((rank, device))

    if not ranked:
        raise SystemExit(
            "No serial port found. Connect the board, use --port, or run: arduino-cli board list"
        )
    ranked.sort(key=lambda item: (item[0], item[1]))
    return ranked[0][1]


def hostlink_packet(command: int, bank: int, patch: int, payload: bytes = b"") -> bytes:
    if len(payload) > HOSTLINK_PAYLOAD_VOICE:
        raise ValueError(f"payload too large: {len(payload)}")
    header = bytes((command, bank, patch, len(payload)))
    body = header + payload
    checksum = 0
    for value in body:
        checksum ^= value
    return HOSTLINK_MAGIC + body + bytes((checksum,))


def drain_serial(ser, duration_s: float = 0.5) -> None:
    deadline = time.monotonic() + duration_s
    while time.monotonic() < deadline:
        waiting = getattr(ser, "in_waiting", 0)
        if waiting:
            ser.read(waiting)
        else:
            time.sleep(0.05)


def read_response_line(ser, timeout_s: float) -> str:
    deadline = time.monotonic() + timeout_s
    buffer = bytearray()
    while time.monotonic() < deadline:
        chunk = ser.read(1)
        if not chunk:
            time.sleep(0.01)
            continue
        if chunk == b"\n":
            return buffer.decode("ascii", errors="replace").strip()
        if chunk in b"\r":
            continue
        buffer.extend(chunk)
    raise TimeoutError("timed out waiting for controller response")


def read_response_ok(ser, timeout_s: float, context: str) -> None:
    """Read lines until OK; ignore spurious firmware debug (e.g. send_start after uClock resume)."""
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            break
        try:
            line = read_response_line(ser, remaining)
        except TimeoutError:
            break
        if line == "OK":
            return
        if line.startswith("ERR"):
            raise RuntimeError(f"{context}: {line}")
        if line in ("send_start", "send_stop"):
            continue
    raise TimeoutError(
        f"{context}: no OK (close serial monitor, reflash firmware, wait for boot, then retry)"
    )


def wait_for_controller_ready(ser, timeout_s: float) -> None:
    """USB open can reset the Mega; Boot() may block ~2 min on bankstick FORMAT."""
    print(
        f"Waiting for controller boot (up to {int(timeout_s)}s; close serial monitor first)...",
        flush=True,
    )
    deadline = time.monotonic() + timeout_s
    tail = ""
    while time.monotonic() < deadline:
        waiting = getattr(ser, "in_waiting", 0)
        if waiting:
            tail = (tail + ser.read(waiting).decode("ascii", errors="replace"))[-4096:]
            if "End of Boot." in tail:
                print("Controller ready (End of Boot.)", flush=True)
                drain_serial(ser, 0.3)
                return
        else:
            time.sleep(0.1)
    print("warning: did not see 'End of Boot.'; trying hostlink anyway", flush=True)
    drain_serial(ser, 0.3)


def send_and_expect_ok(
    ser,
    packet: bytes,
    timeout_s: float,
    context: str,
    *,
    retries: int = 4,
) -> None:
    last_error: Exception | None = None
    for attempt in range(retries):
        ser.write(packet)
        ser.flush()
        try:
            read_response_ok(ser, timeout_s, context)
            return
        except TimeoutError as error:
            last_error = error
            drain_serial(ser, 0.2)
            continue
        except RuntimeError as error:
            last_error = error
            drain_serial(ser, 0.2)
            if "ERR checksum" in str(error) and attempt + 1 < retries:
                continue
            break
    if last_error is not None:
        raise last_error
    raise RuntimeError(f"{context}: failed after {retries} attempts")


def send_cancel_best_effort(ser, timeout_s: float) -> None:
    try:
        send_and_expect_ok(
            ser,
            hostlink_packet(HOSTLINK_CMD_CANCEL, 0, 0),
            timeout_s,
            "cancel",
            retries=1,
        )
    except (TimeoutError, RuntimeError):
        pass


def iter_bank_patches(
    *,
    factory_ino: Path,
    banks_dir: Path | None,
    syx_paths: Sequence[Path],
    bank_numbers: Sequence[int],
) -> Iterable[tuple[int, int, List[int]]]:
    if banks_dir is not None:
        for bank_number in range(2, 10):
            syx_path = banks_dir / f"bank_{bank_number:02d}.syx"
            patches = load_voice_dumps_from_syx(syx_path)
            require_voice_bank(patches, label=syx_path.name)
            for patch_index in range(100):
                yield bank_number, patch_index, patches[patch_index]
        return

    factory_text = factory_ino.read_text()
    if syx_paths:
        if len(syx_paths) != len(bank_numbers):
            raise ValueError("syx file count must match --bank list")
        for syx_path, bank_number in zip(syx_paths, bank_numbers):
            patches = load_voice_dumps_from_syx(syx_path)
            require_voice_bank(patches, label=syx_path.name)
            for patch_index in range(100):
                yield bank_number, patch_index, patches[patch_index]
        return

    for bank_number in range(2, 10):
        rows = parse_factory_bank(factory_text, bank_number)
        for patch_index, patch in enumerate(rows):
            yield bank_number, patch_index, patch


def main() -> int:
    if VOICE_BYTES != HOSTLINK_PAYLOAD_VOICE:
        print(
            f"error: VOICE_BYTES ({VOICE_BYTES}) != hostlink payload ({HOSTLINK_PAYLOAD_VOICE})",
            file=sys.stderr,
        )
        return 1

    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument(
        "--port",
        default=None,
        help="USB serial device (default: auto-detect via pyserial)",
    )
    parser.add_argument(
        "--baud",
        type=int,
        default=115200,
    )
    parser.add_argument(
        "--timeout",
        type=float,
        default=HOSTLINK_DEFAULT_PATCH_TIMEOUT_S,
        help="Per-patch ACK timeout in seconds (default 12; raise if I2C stalls)",
    )
    parser.add_argument(
        "--boot-wait",
        type=float,
        default=180.0,
        help="Seconds to wait for 'End of Boot.' after opening USB (default 180)",
    )
    parser.add_argument(
        "--pace-ms",
        type=float,
        default=3.0,
        help="Delay after each OK before next patch (default 3 ms)",
    )
    parser.add_argument(
        "--factory-ino",
        type=Path,
        default=ROOT / "factory_patch.ino",
        help="Source for PatchFactory_BANK2..9 rows (default: factory_patch.ino)",
    )
    parser.add_argument(
        "--banks-dir",
        type=Path,
        help="Directory with bank_02.syx .. bank_09.syx",
    )
    parser.add_argument("syx", nargs="*", type=Path, help="Optional SysEx per bank")
    parser.add_argument(
        "--bank",
        type=int,
        action="append",
        dest="banks",
        help="Matrix bank number for each syx file (default 2..N)",
    )
    parser.add_argument(
        "--tone-only",
        action="store_true",
        help="TONE cmd: write mem_0/2 only (bytes 8..133); keep mem_1/3 names and metadata",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Count patches only; do not open serial",
    )
    parser.add_argument(
        "-v",
        "--verbose",
        action="store_true",
        help="Print each bank/patch as it is sent (default: progress every 50 patches)",
    )
    parser.add_argument(
        "--first-bank",
        type=int,
        default=2,
        help="First ROM bank to send (default 2)",
    )
    parser.add_argument(
        "--last-bank",
        type=int,
        default=9,
        help="Last ROM bank inclusive (default 9)",
    )
    parser.add_argument(
        "--start-bank",
        type=int,
        help="Resume from this bank (skip earlier slots already on bankstick)",
    )
    parser.add_argument(
        "--start-patch",
        type=int,
        default=0,
        help="Resume from this patch index, with --start-bank (default 0)",
    )
    args = parser.parse_args()
    if args.port is None:
        args.port = detect_default_serial_port()
        print(f"serial port: {args.port}")

    bank_numbers: List[int]
    if args.banks:
        bank_numbers = args.banks
    elif args.syx:
        bank_numbers = list(range(2, 2 + len(args.syx)))
    else:
        bank_numbers = list(range(args.first_bank, args.last_bank + 1))

    patches = list(
        iter_bank_patches(
            factory_ino=args.factory_ino,
            banks_dir=args.banks_dir,
            syx_paths=args.syx,
            bank_numbers=bank_numbers,
        )
    )
    patches = [
        (bank, patch, voice)
        for bank, patch, voice in patches
        if args.first_bank <= bank <= args.last_bank
    ]
    if args.start_bank is not None:
        start_bank = args.start_bank
        start_patch = args.start_patch
        patches = [
            (bank, patch, voice)
            for bank, patch, voice in patches
            if bank > start_bank or (bank == start_bank and patch >= start_patch)
        ]
    if not patches:
        print("error: no patches selected", file=sys.stderr)
        return 1

    print(f"patches to send: {len(patches)}", end="")
    if args.start_bank is not None:
        print(f" (resume bank {args.start_bank} patch {args.start_patch:02d})", end="")
    print()
    if args.dry_run:
        return 0

    command = HOSTLINK_CMD_TONE if args.tone_only else HOSTLINK_CMD_VOICE
    import_started = False
    import_finished = False
    sent = 0

    try:
        with open_serial_port(args.port, baud=args.baud, timeout=0.05) as ser:
            time.sleep(0.5)
            drain_serial(ser, 0.5)
            wait_for_controller_ready(ser, args.boot_wait)

            if args.verbose:
                print("hostlink: ping", flush=True)
            send_and_expect_ok(
                ser,
                hostlink_packet(HOSTLINK_CMD_PING, 0, 0),
                args.timeout,
                "ping",
            )
            if args.verbose:
                print("hostlink: begin import", flush=True)
            send_and_expect_ok(
                ser,
                hostlink_packet(HOSTLINK_CMD_BEGIN, 0, 0),
                args.timeout,
                "begin",
            )
            import_started = True

            patch_total = len(patches)
            for bank, patch, voice in patches:
                if len(voice) != VOICE_BYTES:
                    raise ValueError(f"bank {bank} patch {patch}: expected {VOICE_BYTES} bytes")
                if args.tone_only:
                    payload = bytes(voice[8:134])
                else:
                    payload = bytes(voice)
                if args.verbose:
                    print(
                        f"  [{sent + 1}/{patch_total}] bank {bank} patch {patch:02d} ...",
                        end="",
                        flush=True,
                    )
                send_and_expect_ok(
                    ser,
                    hostlink_packet(command, bank, patch, payload),
                    args.timeout,
                    f"bank {bank} patch {patch}",
                )
                sent += 1
                if args.verbose:
                    print(" OK", flush=True)
                elif sent % 50 == 0:
                    print(f"  {sent}/{patch_total} ...", flush=True)
                if args.pace_ms > 0:
                    time.sleep(args.pace_ms / 1000.0)

            if args.verbose:
                print("hostlink: end import", flush=True)
            send_and_expect_ok(
                ser,
                hostlink_packet(HOSTLINK_CMD_END, 0, 0),
                args.timeout,
                "end",
            )
            import_finished = True
    except KeyboardInterrupt:
        print("\ninterrupted", flush=True)
        raise
    finally:
        if import_started and not import_finished:
            try:
                with open_serial_port(args.port, baud=args.baud, timeout=0.05) as ser:
                    drain_serial(ser, 0.2)
                    send_cancel_best_effort(ser, min(args.timeout, 3.0))
            except OSError:
                pass

    print(f"done: {sent} patches written via USB serial", flush=True)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        print("cancelled", file=sys.stderr)
        raise SystemExit(130)
