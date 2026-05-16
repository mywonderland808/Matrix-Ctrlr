#!/usr/bin/env python3
"""Oberheim Matrix-1000 voice SysEx codec (router-compatible nibble layout)."""

from __future__ import annotations

import re
from pathlib import Path
from typing import Dict, Iterable, List, Optional, Tuple

OBERHEIM_MFG = 0x10
MATRIX_DEVICE = 0x06
CMD_VOICE_DUMP = 0x01
VOICE_BYTES = 134
# F0 10 06 01 <patch> + 268 nibbles + checksum + F7
VOICE_SYSEX_LENGTH = 5 + 2 * VOICE_BYTES + 1 + 1


def decode_voice_nibbles(payload: bytes, offset: int = 0) -> List[int]:
    """Decode 134 voice bytes from sysex[5+2*i] layout (see router.ino)."""
    patch: List[int] = []
    for index in range(VOICE_BYTES):
        low_index = offset + 2 * index
        high_index = low_index + 1
        if high_index >= len(payload):
            raise ValueError(
                f"truncated voice payload: need {2 * VOICE_BYTES} data bytes, got {len(payload) - offset}"
            )
        patch.append((payload[high_index] << 4) + (payload[low_index] & 0x0F))
    return patch


def encode_voice_nibbles(patch: Iterable[int]) -> bytes:
    data = bytearray()
    for value in patch:
        byte_value = int(value) & 0xFF
        data.append(byte_value & 0x0F)
        data.append((byte_value >> 4) & 0x0F)
    return bytes(data)


def voice_checksum(patch: Iterable[int]) -> int:
    return sum(int(value) & 0xFF for value in patch) & 0x7F


def decode_patch_name(patch: Iterable[int]) -> str:
    chars: List[str] = []
    for byte_value in list(patch)[:8]:
        if byte_value < 0x20:
            chars.append(chr(byte_value + 0x40))
        else:
            chars.append(chr(byte_value))
    return "".join(chars)


def encode_patch_name(name: str) -> List[int]:
    padded = name[:8].ljust(8)
    encoded: List[int] = []
    for char in padded:
        code = ord(char)
        if code >= 0x40:
            encoded.append(code - 0x40)
        else:
            encoded.append(code)
    return encoded


def normalize_name(name: str) -> str:
    return "".join(char for char in name.upper() if char.isalnum() or char in "*+'")


def names_match(expected: str, actual: str) -> bool:
    left = normalize_name(expected)
    right = normalize_name(actual)
    if not left or not right:
        return left == right
    if left == right:
        return True
    if left in right or right in left:
        return True
    if len(left) >= 5 and len(right) >= 5 and left[:5] == right[:5]:
        return True
    return False


def split_sysex_messages(data: bytes) -> List[bytes]:
    messages: List[bytes] = []
    index = 0
    while index < len(data):
        if data[index] != 0xF0:
            index += 1
            continue
        end = data.find(0xF7, index + 1)
        if end < 0:
            break
        messages.append(data[index : end + 1])
        index = end + 1
    return messages


def parse_voice_dump(message: bytes) -> Optional[Tuple[int, List[int]]]:
    if len(message) < 10:
        return None
    if message[0] != 0xF0 or message[-1] != 0xF7:
        return None
    if message[1] != OBERHEIM_MFG or message[2] != MATRIX_DEVICE:
        return None
    if message[3] != CMD_VOICE_DUMP:
        return None
    patch_index = message[4]
    try:
        patch = decode_voice_nibbles(message, offset=5)
    except ValueError:
        return None
    return patch_index, patch


def build_voice_dump(patch_index: int, patch: Iterable[int]) -> bytes:
    patch_list = [int(value) & 0xFF for value in patch]
    if len(patch_list) != VOICE_BYTES:
        raise ValueError(f"expected {VOICE_BYTES} bytes, got {len(patch_list)}")
    body = encode_voice_nibbles(patch_list)
    checksum = voice_checksum(patch_list)
    return bytes(
        [0xF0, OBERHEIM_MFG, MATRIX_DEVICE, CMD_VOICE_DUMP, patch_index & 0x7F]
        + list(body)
        + [checksum, 0xF7]
    )


def load_voice_dumps_from_syx(path: Path) -> Dict[int, List[int]]:
    patches: Dict[int, List[int]] = {}
    for message in split_sysex_messages(path.read_bytes()):
        parsed = parse_voice_dump(message)
        if parsed is None:
            continue
        patch_index, patch = parsed
        patches[patch_index] = patch
    return patches


def require_voice_bank(patches: Dict[int, List[int]], *, label: str) -> None:
    """Raise ValueError unless patches has indices 0..99 with 134 bytes each."""
    missing = sorted(set(range(100)) - set(patches.keys()))
    if missing:
        shown = missing[:8]
        suffix = "..." if len(missing) > 8 else ""
        raise ValueError(f"{label}: expected 100 voice dumps, missing indices {shown}{suffix}")
    for patch_index in range(100):
        patch = patches[patch_index]
        if len(patch) != VOICE_BYTES:
            raise ValueError(
                f"{label}: patch {patch_index} has {len(patch)} bytes, expected {VOICE_BYTES}"
            )


def write_bank_syx(path: Path, patches: Dict[int, List[int]], *, bank_number: int) -> None:
    ordered = [patches[index] for index in range(100)]
    data = bytearray()
    for patch_index, patch in enumerate(ordered):
        data.extend(build_voice_dump(patch_index, patch))
    path.write_bytes(data)


def format_patch_row(patch: List[int], patch_index: int) -> str:
    hex_bytes = ", ".join(f"0x{value:02X}" for value in patch)
    return f"  {{{hex_bytes}}}, // patch {patch_index}"


def parse_factory_bank(text: str, bank_number: int) -> List[List[int]]:
    match = re.search(
        rf"PatchFactory_BANK{bank_number}\[100\]\[134\].*?=\s*\{{",
        text,
        flags=re.DOTALL,
    )
    if not match:
        raise ValueError(f"PatchFactory_BANK{bank_number} not found")
    start = match.end()
    depth = 1
    index = start
    while index < len(text) and depth:
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
        index += 1
    block = text[start : index - 1]
    rows: List[List[int]] = []
    for row_index, row in enumerate(re.findall(r"\{([^}]+)\}", block)):
        values = [int(value, 16) for value in re.findall(r"0x[0-9A-Fa-f]+", row)]
        if len(values) != VOICE_BYTES:
            raise ValueError(
                f"PatchFactory_BANK{bank_number}: row {row_index} has {len(values)} bytes, "
                f"expected {VOICE_BYTES}"
            )
        rows.append(values)
    if len(rows) != 100:
        raise ValueError(
            f"PatchFactory_BANK{bank_number}: expected 100 patch rows, parsed {len(rows)}"
        )
    return rows


def parse_patch_names_rom(text: str) -> Dict[int, List[str]]:
    names_by_bank: Dict[int, List[str]] = {}
    for match in re.finditer(r"\{ // bank (\d+) ([^\n]+)\n", text):
        bank_number = int(match.group(1))
        start = match.start()
        end_match = re.search(r"\{ // bank ", text[match.end() :])
        end = match.end() + end_match.start() if end_match else text.find("};", start)
        block = text[start:end]
        names_by_bank[bank_number] = re.findall(r'"([^"]*)"', block)
    return names_by_bank
