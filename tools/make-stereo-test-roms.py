#!/usr/bin/env python3
"""StereoStation - test cartridges for the 3D glasses, one for each console:

    python3 tools/make-stereo-test-roms.py <folder>      -> <folder>/glasses3d.sms, <folder>/glasses3d.nes

Each switches its glasses' shutter every frame, as the real 3D games do, and paints the screen for the eye it opened:
red for the left eye, blue for the right. tools/test-stereo-cores.sh runs them, and checks that each eye gets its own
colour.
  Master System: the SegaScope 3-D Glasses, bit 0 written at $FFF8 (1: the left eye; as Gearsystem has it), in the
                 VBlank interrupt, with the background palette's colour 0 (the screen, every tile blank).
  NES/Famicom:   the Famicom 3D System, $4016 bit 1 (0: the next field is the left eye's; nesdev.org), in the NMI, with
                 the universal background colour ($3F00).

SPDX-License-Identifier: GPL-3.0-or-later
"""
import struct
import sys
from pathlib import Path


def sms():
    rom = bytearray(0x20000)  # 128 KB: Sega's mapper, as the 3-D games use (a 32 KB cartridge has none, nor $FFF8)
    code = bytes([
        0xF3,                    # $0000 di
        0xED, 0x56,              # im 1
        0x31, 0xF0, 0xDF,        # ld sp,$DFF0
        0xC3, 0x00, 0x01,        # jp $0100
    ])
    rom[0:len(code)] = code
    vblank = bytes([
        0xF5,                    # $0038 push af
        0xDB, 0xBF,              # in a,($BF)        (acknowledges the interrupt)
        0x3A, 0x00, 0xC0,        # ld a,($C000)      the eye: 1 left, 0 right
        0xEE, 0x01,              # xor 1
        0x32, 0x00, 0xC0,        # ld ($C000),a
        0x32, 0xF8, 0xFF,        # ld ($FFF8),a      the glasses
        0x3E, 0x00,              # ld a,$00          CRAM 0: blank tiles' colour (all VRAM is tile 0, blank)
        0xD3, 0xBF,              # out ($BF),a
        0x3E, 0xC0,              # ld a,$C0
        0xD3, 0xBF,              # out ($BF),a
        0x3A, 0x00, 0xC0,        # ld a,($C000)
        0xB7,                    # or a
        0x3E, 0x30,              # ld a,$30          blue (--BBGGRR)
        0x28, 0x02,              # jr z,+2
        0x3E, 0x03,              # ld a,$03          red
        0xD3, 0xBE,              # out ($BE),a
        0xF1,                    # pop af
        0xFB,                    # ei
        0xED, 0x4D,              # reti
    ])
    rom[0x38:0x38 + len(vblank)] = vblank
    main = bytes([
        0x3E, 0x04, 0xD3, 0xBF, 0x3E, 0x80, 0xD3, 0xBF,   # reg 0 = $04: mode 4
        0x3E, 0xE0, 0xD3, 0xBF, 0x3E, 0x81, 0xD3, 0xBF,   # reg 1 = $E0: the display on, VBlank interrupts
        0x3E, 0xF0, 0xD3, 0xBF, 0x3E, 0x87, 0xD3, 0xBF,   # reg 7 = $F0: the backdrop, sprite colour 0
        0x3E, 0x01, 0x32, 0x00, 0xC0,                     # the eye: starts as the left
        0xFB,                                             # ei
        0x18, 0xFE,                                       # jr $ (wait)
    ])
    rom[0x100:0x100 + len(main)] = main
    rom[0x7FF0:0x7FF8] = b"TMR SEGA"
    rom[0x7FFF] = 0x4F  # an export SMS, 128 KB
    return bytes(rom)


def nes():
    prg = bytearray(0x4000)  # at $C000
    base = 0xC000
    reset = [
        0x78, 0xD8, 0xA2, 0xFF, 0x9A,            # sei, cld, ldx #$FF, txs
        0x2C, 0x02, 0x20, 0x10, 0xFB,            # wait: bit $2002, bpl wait
        0x2C, 0x02, 0x20, 0x10, 0xFB,            # (twice: the PPU warms up)
        0xA9, 0x00, 0x85, 0x00,                  # lda #0, sta $00     the eye: 0 left
        0xA9, 0x80, 0x8D, 0x00, 0x20,            # lda #$80, sta $2000 NMI on
        0xA9, 0x0A, 0x8D, 0x01, 0x20,            # lda #$0A, sta $2001 the background on
    ]
    reset += [0x4C] + list(struct.pack("<H", base + len(reset)))  # jmp *
    nmi_at = base + 0x100
    nmi = [
        0x48,                                    # pha
        0xA5, 0x00, 0x49, 0x01, 0x85, 0x00,      # lda $00, eor #1, sta $00    the next eye
        0x0A, 0x8D, 0x16, 0x40,                  # asl a, sta $4016            OUT1: 0 left, 1 right
        0xAD, 0x02, 0x20,                        # lda $2002
        0xA9, 0x3F, 0x8D, 0x06, 0x20, 0xA9, 0x00, 0x8D, 0x06, 0x20,  # $2006 = $3F00
        0xA5, 0x00, 0xD0, 0x04,                  # lda $00, bne right
        0xA9, 0x16, 0xD0, 0x02,                  # lda #$16 (red), bne store
        0xA9, 0x12,                              # right: lda #$12 (blue)
        0x8D, 0x07, 0x20,                        # store: sta $2007
        0xA9, 0x00, 0x8D, 0x06, 0x20, 0x8D, 0x06, 0x20,              # $2006 = 0
        0x8D, 0x05, 0x20, 0x8D, 0x05, 0x20,      # the scroll: 0, 0
        0xA9, 0x80, 0x8D, 0x00, 0x20,            # $2000
        0x68, 0x40,                              # pla, rti
    ]
    prg[0:len(reset)] = bytes(reset)
    prg[0x100:0x100 + len(nmi)] = bytes(nmi)
    prg[0x3FFA:0x4000] = struct.pack("<HHH", nmi_at, base, base)
    header = b"NES\x1a" + bytes([1, 1, 0, 0]) + bytes(8)
    return header + bytes(prg) + bytes(0x2000)


if __name__ == "__main__":
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    (out / "glasses3d.sms").write_bytes(sms())
    (out / "glasses3d.nes").write_bytes(nes())
