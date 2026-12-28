#!/usr/bin/env python3
"""Macht aus fw.bin die Datei elegoo.bin für den SD-Bootloader des Boards V1.2.

Der Bootloader erwartet die Bytes 320 bis 31039 mit einem festen Muster verknüpft
(siehe scripts/update_mks_robin.py in Klipper)."""
import sys
MUSTER = bytes.fromhex('A3BDAD0D4111BB8DDC802DD0D2C49B1E26EBE3334A15E40AB3B13C93BBAFF73E')
d = bytearray(open(sys.argv[1], 'rb').read())
for i in range(320, min(31040, len(d))):
    d[i] ^= MUSTER[i & 31]
open(sys.argv[2], 'wb').write(d)
