#!/usr/bin/env python3
"""MegaStation - a test cartridge for the Sega VR headset emulation (cores/blastem/patches/0014-sega-vr-headset.patch).

    python3 tools/make-segavr-test-rom.py out.md

It talks to the headset on port 2 the way Sega of America's driver does (VRrev3, in Nuclear Rush): idle, reset, idle,
the ID's two nibbles, then a read of five nibbles. Then, in its VBlank handler, as Nuclear Rush does: it sets the
backdrop for the eye shown next, the other one from the shutter the last read reported open (red for the left, after
a read of R; blue for the right, after L), then reads the headset again on every other VBlank. tools/test-blastem.sh segavr runs it and checks that each frame the core says is the left eye's is
red, and each right eye's is blue; and that the ID and the head's angles came through.

What it leaves in RAM (68000 addresses):
  $FF0000  the answers to idle, reset, idle ($70 $00 $70 with TL; masked as the driver masks them)
  $FF0003  the ID's nibbles ($08 $00)
  $FF0010  the last read's five nibbles (L R X8 Y8, X7-X4, X3-X0, Y7-Y4, Y3-Y0)
  $FF0100  the VBlank count

SPDX-License-Identifier: GPL-3.0-or-later
"""
import struct
import sys


class Asm:
    """Just the 68000 instructions this cartridge needs, with labels for its short branches."""

    def __init__(self, origin):
        self.origin, self.code, self.labels, self.fixups = origin, bytearray(), {}, []

    def w(self, *words):
        for word in words:
            self.code += struct.pack(">H", word)

    def l(self, value):
        self.code += struct.pack(">I", value)

    def label(self, name):
        self.labels[name] = self.origin + len(self.code)

    def here(self):
        return self.origin + len(self.code)

    def branch(self, opcode, name):  # bra.s / beq.s / bne.s
        self.fixups.append((len(self.code), name))
        self.w(opcode)

    def resolve(self):
        for at, name in self.fixups:
            disp = self.labels[name] - (self.origin + at + 2)
            assert -128 <= disp < 128 and disp != 0, (name, disp)
            self.code[at + 1] = disp & 0xFF
        return bytes(self.code)

    # move.b #imm,(a0)
    def put(self, value):
        self.w(0x10BC, value)

    # move.b (a0),d2 ; andi.b #mask,d2 ; move.b d2,abs.l
    def get(self, address, mask=0x7F):
        self.w(0x1410, 0x0202, mask)
        self.w(0x13C2)
        self.l(address)


def build():
    a = Asm(0x200)
    # start: the port's TH and TR are outputs, then the driver's handshake
    a.label("start")
    a.w(0x46FC, 0x2700)                   # move #$2700,sr  (no interrupts yet)
    a.w(0x13FC, 0x0060); a.l(0xA1000B)    # move.b #$60,$A1000B
    a.w(0x41F9); a.l(0xA10005)            # lea $A10005,a0
    a.put(0x60); a.get(0xFF0000)          # idle: $70
    a.put(0x40); a.get(0xFF0001)          # reset: TL=0
    a.put(0x60); a.get(0xFF0002)          # idle: $70
    a.put(0x20); a.get(0xFF0003, 0x0F)    # the ID: $8
    a.put(0x00); a.get(0xFF0004, 0x0F)    # reserved: $0
    for i, v in enumerate((0x20, 0x00, 0x20, 0x00, 0x20)):  # the first read
        a.put(v); a.get(0xFF0010 + i, 0x0F)
    a.put(0x60)                           # idle
    # the display on, VBlank interrupts on, and wait for them
    a.w(0x33FC, 0x8164); a.l(0xC00004)    # move.w #$8164,$C00004  display on, VINT on
    a.w(0x33FC, 0x8700); a.l(0xC00004)    # move.w #$8700,$C00004  backdrop: colour 0
    a.w(0x46FC, 0x2000)                   # move #$2000,sr
    a.label("wait")
    a.branch(0x6000, "wait")              # bra.s wait

    # VBlank: the backdrop for the eye shown next (the other from the last read's), then (every other VBlank) a read
    a.label("vblank")
    a.w(0x1039); a.l(0xFF0010)            # move.b $FF0010,d0   L R X8 Y8
    a.w(0x323C, 0x000E)                   # move.w #$000E,d1    red
    a.w(0x0800, 0x0002)                   # btst #2,d0          R open now: the left eye's next
    a.branch(0x6600, "colour")            # bne.s colour
    a.w(0x323C, 0x0E00)                   # move.w #$0E00,d1    blue
    a.label("colour")
    a.w(0x23FC); a.l(0xC0000000); a.l(0xC00004)  # move.l #$C0000000,$C00004  CRAM write, colour 0
    a.w(0x33C1); a.l(0xC00000)            # move.w d1,$C00000
    a.w(0x5239); a.l(0xFF0100)            # addq.b #1,$FF0100
    a.w(0x0839, 0x0000); a.l(0xFF0100)    # btst #0,$FF0100
    a.branch(0x6700, "done")              # beq.s done
    a.w(0x41F9); a.l(0xA10005)            # lea $A10005,a0
    for i, v in enumerate((0x20, 0x00, 0x20, 0x00, 0x20)):
        a.put(v); a.get(0xFF0010 + i, 0x0F)
    a.put(0x60)                           # idle
    a.label("done")
    a.w(0x4E73)                           # rte
    code = a.resolve()

    rom = bytearray(0x20000)
    rom[0:8] = struct.pack(">II", 0x00FFFE00, a.labels["start"])
    for vector in range(2, 64):           # every exception to the VBlank handler's rte would hide crashes: to start
        rom[vector * 4:vector * 4 + 4] = struct.pack(">I", a.labels["start"])
    rom[0x78:0x7C] = struct.pack(">I", a.labels["vblank"])  # level 6: VBlank
    rom[0x100:0x110] = b"SEGA MEGA DRIVE "
    rom[0x120:0x130] = b"SEGA VR TEST    "
    rom[0x1A0:0x1A8] = struct.pack(">II", 0, len(rom) - 1)
    rom[0x1F0:0x1F3] = b"JUE"
    rom[0x200:0x200 + len(code)] = code
    return bytes(rom)


if __name__ == "__main__":
    open(sys.argv[1], "wb").write(build())
