#!/usr/bin/env python3
"""Writes keyboard bindings for controller port 1 into a Dusklight test profile.

Dev tool: the bindings go into a Dusklight *test* user folder (--user-dir), so
automated tests can drive the game with key presses. Never point it at the
player's real profile.

  lab_keyboard.py <lab-user-dir>

Layout (GameCube pad):  stick W/A/S/D, C-stick numpad 8/4/2/6, A=K, B=J, X=L,
Y=I, Z=Q, L=U, R=O, Start=Enter, D-pad = arrow keys.
"""

from __future__ import annotations

import os
import struct
import sys

# SDL3 scancodes
SC = {
    "A": 4,
    "D": 7,
    "E": 8,
    "I": 12,
    "J": 13,
    "K": 14,
    "L": 15,
    "O": 18,
    "Q": 20,
    "S": 22,
    "U": 24,
    "W": 26,
    "ENTER": 40,
    "RIGHT": 79,
    "LEFT": 80,
    "DOWN": 81,
    "UP": 82,
    "KP2": 90,
    "KP4": 92,
    "KP6": 94,
    "KP8": 96,
}

# Order and identifiers must match aurora's g_defaultKeys / g_defaultKeyAxis.
BUTTONS = [
    ("K", 0x0100),
    ("J", 0x0200),
    ("L", 0x0400),
    ("I", 0x0800),
    ("ENTER", 0x1000),
    ("Q", 0x0010),
    ("U", 0x0040),
    ("O", 0x0020),
    ("UP", 0x0008),
    ("DOWN", 0x0004),
    ("LEFT", 0x0001),
    ("RIGHT", 0x0002),
]
AXES = [
    ("D", 0),
    ("A", 1),
    ("W", 2),
    ("S", 3),
    ("KP6", 4),
    ("KP4", 5),
    ("KP8", 6),
    ("KP2", 7),
    ("U", 8),
    ("O", 9),
]
INVALID = -1


def port_block(active: bool) -> bytearray:
    """Builds the bindings block of one controller port.

    Args:
        active: True for the port that gets the key layout; False writes every
            button and axis as unbound (INVALID).

    Returns:
        The port's block: an enabled byte, then one record per entry of BUTTONS
        and of AXES, little-endian.
    """
    out = bytearray(struct.pack("<B", 1 if active else 0))
    for key, button in BUTTONS:
        out += struct.pack("<iHxx", SC[key] if active else INVALID, button)
    for key, axis in AXES:
        out += struct.pack("<iHh", SC[key] if active else INVALID, axis, 0)
    return out


def main() -> None:
    """Writes keyboard_bindings.dat into the folder named by sys.argv[1]."""
    lab = sys.argv[1]
    os.makedirs(lab, exist_ok=True)
    data = bytearray(b"KBND" + struct.pack("<i", 3))
    data += b"\0" * (32 - len(data))
    for port in range(4):
        data += port_block(port == 0)
    path = os.path.join(lab, "keyboard_bindings.dat")
    with open(path, "wb") as f:
        f.write(data)
    print("wrote %s (%d bytes)" % (path, len(data)))


if __name__ == "__main__":
    main()
