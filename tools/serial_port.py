#!/usr/bin/env python3
"""Open a serial port for hostlink tools (pyserial or Linux stdlib fallback)."""

from __future__ import annotations

import array
import fcntl
import os
import select
import struct
import sys
import termios
from typing import Any

if sys.platform != "linux":
    _LINUX = False
else:
    _LINUX = True
    _TIOCMGET = getattr(termios, "TIOCMGET", 0x5415)
    _TIOCMSET = getattr(termios, "TIOCMSET", 0x5416)
    _TIOCM_DTR = getattr(termios, "TIOCM_DTR", 0x002)
    _FIONREAD = getattr(termios, "FIONREAD", 0x541B)

_BAUD_TO_TERMIOS = {
    9600: termios.B9600,
    19200: termios.B19200,
    38400: termios.B38400,
    57600: termios.B57600,
    115200: termios.B115200,
}


class LinuxSerialPort:
    """Minimal 8N1 serial port (Linux) without pyserial."""

    def __init__(self, device: str, baud: int = 115200, timeout: float = 0.05) -> None:
        if baud not in _BAUD_TO_TERMIOS:
            raise ValueError(f"unsupported baud rate: {baud}")
        self._timeout = timeout
        self.fd = os.open(device, os.O_RDWR | os.O_NOCTTY)
        try:
            self._configure(baud)
            self._set_dtr(False)
        except Exception:
            os.close(self.fd)
            raise

    def _configure(self, baud: int) -> None:
        attrs = termios.tcgetattr(self.fd)
        iflag, oflag, cflag, lflag, ispeed, ospeed, cc = attrs
        iflag = 0
        oflag = 0
        lflag = 0
        cflag = termios.CS8 | termios.CREAD | termios.CLOCAL
        speed = _BAUD_TO_TERMIOS[baud]
        ispeed = ospeed = speed
        cc[termios.VMIN] = 0
        cc[termios.VTIME] = 0
        termios.tcsetattr(self.fd, termios.TCSANOW, [iflag, oflag, cflag, lflag, ispeed, ospeed, cc])
        termios.tcflush(self.fd, termios.TCIFLUSH)

    def _set_dtr(self, enabled: bool) -> None:
        if not _LINUX:
            return
        flags = struct.unpack("I", fcntl.ioctl(self.fd, _TIOCMGET, struct.pack("I", 0)))[0]
        if enabled:
            flags |= _TIOCM_DTR
        else:
            flags &= ~_TIOCM_DTR
        fcntl.ioctl(self.fd, _TIOCMSET, struct.pack("I", flags))

    @property
    def in_waiting(self) -> int:
        buffer = array.array("i", [0])
        fcntl.ioctl(self.fd, _FIONREAD, buffer, True)
        return int(buffer[0])

    def read(self, size: int = 1) -> bytes:
        ready, _, _ = select.select([self.fd], [], [], self._timeout)
        if not ready:
            return b""
        return os.read(self.fd, size)

    def write(self, data: bytes) -> int:
        return os.write(self.fd, data)

    def flush(self) -> None:
        termios.tcdrain(self.fd)

    def close(self) -> None:
        os.close(self.fd)

    def __enter__(self) -> LinuxSerialPort:
        return self

    def __exit__(self, *args: Any) -> None:
        self.close()


def open_serial_port(device: str, baud: int = 115200, timeout: float = 0.05) -> Any:
    try:
        import serial  # type: ignore

        return serial.Serial(device, baud, timeout=timeout, dsrdtr=False, rtscts=False)
    except ImportError:
        if not _LINUX:
            raise RuntimeError(
                "pyserial is not installed and stdlib serial is only supported on Linux. "
                "Install pyserial or use: sudo pacman -S python-pyserial"
            ) from None
        return LinuxSerialPort(device, baud=baud, timeout=timeout)
