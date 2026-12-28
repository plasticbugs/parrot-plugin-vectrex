#!/usr/bin/env python3
"""mkbig.py OUT.vec [128|192|256]: a big cartridge that tests itself.

Our own 6809 program, assembled here. The same code is at the start of all
four banks, so it can switch between them where it stands, and each bank has
marks of its own. It tries every bank (PB6 by its direction bit, /IRQ held
low by timer 1 and by the shift register), and the flash: its number,
an erase, programming, and a write without the unlocking bytes. The answers
go into RAM at $C900 (test/big.c looks there) and on the screen, through the
system ROM's text: ALL OK, or the number of the first check that failed.

RUNS counts the times it has been started, in the flash. It goes up by one
each time if the saves work (to 9).
"""
import sys

IMM = dict(lda=0x86, ldb=0xC6, anda=0x84, cmpa=0x81, cmpb=0xC1, adda=0x8B, orcc=0x1A)
EXT = dict(lda=0xB6, ldb=0xF6, sta=0xB7, stb=0xF7, inc=0x7C, clr=0x7F, jsr=0xBD, tst=0x7D, cmpa=0xB1, adda=0xBB)
IMM16 = dict(ldx=(0x8E,), ldy=(0x10, 0x8E), ldu=(0xCE,), ldd=(0xCC,), cmpx=(0x8C,))
INH = dict(rts=0x39, nop=0x12, incb=0x5C, clra=0x4F, clrb=0x5F)
REL = dict(bra=0x20, bne=0x26, beq=0x27, bcs=0x25, bpl=0x2A)
POST = {",x+": 0x80, ",y+": 0xA0, ",u+": 0xC0, ",-x": 0x82, ",y": 0xA4}
IDX = dict(lda=0xA6, sta=0xA7, cmpa=0xA1)


def assemble(src, org, sym):
    """two passes over lines of `label:`, `op arg` and `db ...`; sym: names known already"""
    sym = dict(sym)
    def val(t, final):
        t = t.strip()
        for op in "+-":
            if op in t[1:]:
                a, b = t.rsplit(op, 1)
                return val(a, final) + (val(b, final) if op == "+" else -val(b, final))
        if t[0] == "$": return int(t[1:], 16)
        if t.isdigit(): return int(t)
        if t not in sym and final: raise SystemExit(f"no such label: {t}")
        return sym.get(t, 0)
    for final in (False, True):
        out = bytearray()
        for line in src.splitlines():
            line = line.split(";")[0].rstrip()
            if not line: continue
            if line[0] != " ":
                name, _, line = line.partition(":")
                sym[name] = org + len(out)
                if not line.strip(): continue
            op, _, arg = line.strip().partition(" ")
            arg = arg.strip()
            if op == "db":
                for part in arg.split(","):
                    part = part.strip()
                    out += part.strip('"').encode() if part[0] == '"' else bytes([val(part, final) & 255])
            elif op == "dw": out += val(arg, final).to_bytes(2, "big")
            elif op in INH: out.append(INH[op])
            elif op in REL:
                d = val(arg, final) - (org + len(out) + 2)
                if final and not -128 <= d <= 127: raise SystemExit(f"too far: {line}")
                out += bytes([REL[op], d & 255])
            elif arg[0] == "#" and op in IMM16: out += bytes(IMM16[op]) + (val(arg[1:], final) & 0xFFFF).to_bytes(2, "big")
            elif arg[0] == "#": out += bytes([IMM[op], val(arg[1:], final) & 255])
            elif arg in POST: out += bytes([IDX[op], POST[arg]])
            else: out += bytes([EXT[op]]) + (val(arg, final) & 0xFFFF).to_bytes(2, "big")
    return bytes(out), sym


# what each check must find, in the order the program makes them (its results are at $C900)
def expected(kind):
    two = kind == 128
    want = [3]                                                      # the bank it starts in
    for b in range(4):
        seen = b | 2 if two else b
        want += [seen, 0x70 | seen, 0x80 | seen, 0xB0 | seen]       # $0800 $7FFE $8000 $BFFE
    want += [2 if two else 0]                                       # bank 0 by the shift register
    want += [3]                                                     # and back
    want += [0xBF, 0xB5 if two else 0xB6, 0x67]                     # the flash's number, then the byte that is there
    want += [0x5A, 0xFF, 0xFF, 0x5A]                                # bank 1's sector $9000 erased, not its neighbours
    want += [0x5A, 0x50, 0xFF]                                      # programmed, programmed over, written without unlocking
    want += [0x5A]                                                  # bank 2's $9123, as it was
    return want


SRC = """
        db "g GCE 2026",$80     ; what the system ROM looks for
        dw $FD0D                ; its music
        db $F8,$50,$20,$BE,"BIG CART TEST",$80,0
start:  orcc #$50
        lda $0800
        ldy #RES
        sta ,y+
        clr bank
each:   lda bank
        jsr pick
        lda $0800
        sta ,y+
        lda $7FFE
        sta ,y+
        lda $8000
        sta ,y+
        lda $BFFE
        sta ,y+
        inc bank
        lda bank
        cmpa #4
        bne each
        lda #3
        jsr pick
        lda #$DF                ; PB6 low, and /IRQ low by the shift register
        sta $D002
        lda #$98
        sta $D00B
        lda #$84
        sta $D00E
        clr $D00A
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        nop
        lda $0800
        sta ,y+
        lda #$04
        sta $D00E
        lda #3
        jsr pick
        lda $0800
        sta ,y+
        ldx #RAMSRC             ; the flash's part runs in RAM: the chip can't be read while it works
        ldu #RAM
copy:   lda ,x+
        sta ,u+
        cmpx #RAMSRC+RAMLEN
        bne copy
        jsr RAM
        lda #3
        jsr pick
        ldx #WANT               ; the answers looked at
        ldy #RES
        clrb
look:   incb
        lda ,x+
        cmpa ,y
        bne bad
        lda ,y+
        cmpx #WANTEND
        bne look
        clrb
bad:    stb $C8F0               ; 0, or the check that failed
        ldu #OKTEXT
        ldx #LINE
        cmpb #0
        beq cpy
        ldu #BADTEXT
cpy:    lda ,u+
        sta ,x+
        bpl cpy
        tst $C8F0
        beq runs
        lda $C8F0               ; two digits
        clrb
tens:   cmpa #10
        bcs ones
        adda #$F6
        incb
        bra tens
ones:   adda #$30
        sta LINE+11
        lda #$30
        stb bank
        adda bank
        sta LINE+10
runs:   ldu #RUNTEXT
        ldx #LINE2
cpy2:   lda ,u+
        sta ,x+
        bpl cpy2
        lda $C8F1
        adda #$30
        sta LINE2+5
        lda #$A5
        sta $C8F2               ; done
        lda #$98                ; as the system ROM wants the VIA
        sta $D00B
show:   jsr $F192               ; Wait_Recal
        jsr $F2A5               ; Intensity_5F
        ldd #$20B0
        ldu #LINE
        jsr $F37A               ; Print_Str_d
        ldd #$00B0
        ldu #LINE2
        jsr $F37A
        bra show

pick:   sta bank                ; the bank in A
        lda #$40
        sta $D00E               ; no interrupt from timer 1: /IRQ high
        clr $D000               ; PB6's own bit is low
        lda bank
        anda #1
        beq low
        lda #$9F                ; PB6 an input: high
        bra dir
low:    lda #$DF
dir:    sta $D002
        lda bank
        anda #2
        bne out
        clr $D00B
        lda #$C0
        sta $D00E
        lda #4
        sta $D004
        clr $D005               ; timer 1, four cycles
        nop
        nop
        nop
        nop
        nop
        nop
out:    rts
OKTEXT: db "ALL OK",$80
BADTEXT: db "CHECK NO. 00",$80
RUNTEXT: db "RUNS 0",$80
"""

# (assembled to run at RAM; it uses the bank the code before it left: 3)
RAMCODE = """
        lda #$90
        jsr cmd
        lda $0000
        sta ,y+
        lda $0001
        sta ,y+
        lda #$F0
        sta $0000
        lda $0000
        sta ,y+
        lda #1                  ; bank 1: a sector erased
        jsr PICK
        lda #$80
        jsr cmd
        lda #$AA
        sta $5555
        lda #$55
        sta $2AAA
        lda #$30
        sta $9000
        jsr wait
        lda $8FFF
        sta ,y+
        lda $9000
        sta ,y+
        lda $9FFF
        sta ,y+
        lda $A000
        sta ,y+
        lda #$A0
        jsr cmd
        lda #$5A
        sta $9123
        jsr wait
        lda $9123
        sta ,y+
        lda #$A0
        jsr cmd
        lda #$F0
        sta $9123
        jsr wait
        lda $9123
        sta ,y+
        lda #$12
        sta $9200
        lda $9200
        sta ,y+
        lda #2
        jsr PICK
        lda $9123
        sta ,y+
        clrb                    ; bank 2's $A000-$A008: a byte cleared each run
        ldx #$A000
next:   incb
        cmpb #10
        beq full
        lda ,x+
        beq next
        stb $C8F1
        lda #$A0
        jsr cmd
        clra
        sta ,-x
        jsr wait
        rts
full:   lda #9
        sta $C8F1
        rts
cmd:    ldb #$AA
        stb $5555
        ldb #$55
        stb $2AAA
        sta $5555
        rts
wait:   lda $9000               ; the chip's toggle bit: until two reads agree
        cmpa $9000
        rts
"""


def build(kind):
    want = bytes(expected(kind))
    names = dict(RES=0xC900, RAM=0xC940, LINE=0xC8D0, LINE2=0xC8E0, bank=0xC8F3, RAMSRC=0x400, RAMLEN=1, WANT=0x600, WANTEND=0x600 + len(want))
    code, sym = assemble(SRC, 0, names)
    ramcode, _ = assemble(RAMCODE, names["RAM"], dict(PICK=sym["pick"]))
    code, _ = assemble(SRC, 0, dict(names, RAMLEN=len(ramcode)))
    assert len(code) <= 0x400 and len(ramcode) <= 0x160, (len(code), len(ramcode))
    banks = []
    for b in range(4):
        d = bytearray(b"\xFF" * 0x10000)
        d[0x700:0xC000] = b"\x5A" * 0xB900
        d[:len(code)] = code
        d[0x400:0x400 + len(ramcode)] = ramcode
        d[0x600:0x600 + len(want)] = want
        d[0x800] = b
        for at in (0x7FFE, 0x8000, 0xBFFE): d[at] = at >> 8 & 0xF0 | b
        d[0xA000:0xB000] = b"\xFF" * 0x1000 if b == 2 else b"\x5A" * 0x1000
        banks.append(bytes(d))
    if kind == 128: return b"".join(banks[2:])
    if kind == 192: return b"".join(b[:0xC000] for b in banks)
    return b"".join(banks)


if __name__ == "__main__":
    open(sys.argv[1], "wb").write(build(int(sys.argv[2]) if len(sys.argv) > 2 else 256))
