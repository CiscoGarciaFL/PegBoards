# TI-99/4A VGMComp2 and Attract-Mode Engineering Notes

These notes record the failures and fixes discovered while integrating a
VGMComp2 SBF player with a bank-switched TI-99/4A cartridge. They are intended
to be reusable in later games.

## Prove audio separately first

Before combining music, graphics, keyboard scanning, and cartridge paging,
build a minimal cartridge that only starts the SBF and calls `SongLoop` once
per VBlank. This establishes three facts independently:

- the SBF payload is valid;
- the player has been assembled for the intended workspace and sound chip;
- the 60 Hz service loop and cartridge format are correct.

Peg Boards keeps this test as `targets/ti994a/src/audio_test.a99`, producing
`targets/ti994a/build/title_audio_testC.bin`.

## Treat the player workspace as destroyed

The optimized TI VGMComp2 player uses nearly every register in its active
workspace. Peg Boards therefore calls `SongLoop` under the console GPL
workspace at `>83E0`, while the game itself uses `>8300`:

```asm
       LWPI >83E0
       BL   @SongLoop
       LWPI >8300
```

Changing workspace protects the game registers, but it also means the player
overwrites values that console ROM routines expect to find in GPL registers.
Before calling `KSCAN`, restore its VDP/GROM port images:

```asm
       LWPI >83E0
       LI   R13,>9800
       LI   R14,>0100
       LI   R15,>8C02
       BL   @>000E
       LWPI >8300
```

Also give `KSCAN` a known temporary GPL sub-stack. Peg Boards stores `>50` in
the byte at `>8373`, placing the two-byte temporary return below the stream
table and above the player scalars.

Failure to restore these values caused corrupt cartridge-bank accesses,
illegal-opcode floods, a black display, and intermittent tones that sounded
like a broken SBF decoder even though the decoder was not the root cause.

## `CLR` does not set the TMS9900 condition flags

`CLR R0` produces a zero value but leaves the status flags unchanged. A helper
that returns with `CLR R0` followed by a caller's `JNE` can therefore report a
false failure based on stale flags.

For success/failure helpers, use an instruction that establishes the intended
flags, such as:

```asm
       LI   R0,0
       B    *R11
```

This bug made successful VRAM operations restart or abort the attract sequence
while VDP register 1 remained blanked. Inspect both the return value and the
status word when debugging branch behavior.

## Bank switches must execute from unpaged memory

On a paged cartridge, writing the mapper changes the code visible at
`>6000->7FFF` immediately. Code such as this is unsafe when fetched from the
cartridge window:

```asm
       CLR  @>6000          * select another bank
       B    @>6020          * now fetched from that other bank
```

Copy the entire switch-and-jump sequence to scratchpad RAM first and branch to
the relocated address. Calls into other banks and returns to the resident menu
must follow the same rule. Relative branches inside a copied gateway relocate
naturally; absolute references to labels in its ROM copy do not. Compute the
scratchpad entry using the label offset:

```asm
       B    @SPCODE+SPEXIT-VMBWB
```

The earlier Peg Boards exit branched to the ROM label, switched banks there,
and then interpreted unrelated bytes in bank 0 as the next instruction. That
was the keypress glitch at the end of attract mode.

## Keep music serviced during graphics work

Call `SongLoop` exactly once per displayed frame. Large VRAM operations should
be divided into bounded chunks, with a VBlank/player/keyboard service between
chunks. Peg Boards uses at most 224 VDP data writes per conservative chunk.

The same frame helper returns a small event code:

- `0`: continue the sequence;
- `1`: a key was pressed;
- `2`: the song ended.

This lets logo fades, banked copies, waits, and title animation remain
interruptible without duplicating audio or keyboard logic.

Frame service must also preserve whether the display is currently blanked.
Peg Boards polls `KSCAN` during long VRAM transfers; its keyboard wrapper must
restore VDP register 1 from the console shadow at `>83D4`, not hard-code the
visible value `>E0`. Hard-coding `>E0` silently re-enabled the screen during
title-cache construction and exposed triangle patterns as they were copied
top-to-bottom. The later blank name table then hid them, making the symptom
look like a mysterious pre-scroll flood rather than an input-service bug.

## Color zero and atomic name-table animation

On the TMS9918A, color zero means the global backdrop color from VDP register
7. It does not exchange a tile's foreground and background colors. A zero
foreground makes set pattern pixels show the backdrop; a zero background does
the same for clear pattern pixels. Sprite color zero is transparent/invisible.

Rewriting a growing picture's patterns and colors during successive VBlanks
still exposes intermediate states once the work exceeds one blanking interval.
Peg Boards avoids that for the title entrance by keeping two name tables at
`>1800` and `>1C00`:

1. Board patterns and colors are cached once in each Graphics II screen band.
2. The next 32x24 name table is assembled while it is hidden.
3. At the first instructions after VBlank is detected, VDP register 2 switches
   to the completed table.
4. Music playback and keyboard polling run after the switch, then the former
   visible table becomes the next hidden work area.

The ordering in step 3 matters. An earlier version waited for VBlank, serviced
VGMComp2 and `KSCAN`, and only then changed register 2. That work could consume
the blanking interval, producing a raster split with the old table on one part
of the screen and the new table on the rest. The visual symptom resembled a
duplicated or increasingly strobed triangle even though both tables were
individually correct.

This technique makes each eight-pixel step atomic. It does not create
pixel-smooth scrolling—the TMS9918A still changes at character-row granularity
here—but it prevents partially redrawn board frames.

## SBF and cartridge-bank planning

Keep each independently selectable song in its own SBF source file. Pack songs
together only in the generated cartridge layout. A practical target is under
6 KiB per song, with roughly 7-8 KiB as the hard single-bank ceiling unless a
cross-bank stream reader is added.

For a 64 KiB, eight-bank cartridge, reserve capacity for code and graphics
before assigning every free bank to audio. Peg Boards targets roughly 12-16
KiB of additional music beyond its title song and groups related ending cues
into a bank only when their combined generated size fits.

## Debugging order that worked

1. Run the standalone audio cartridge.
2. Confirm `songActive`, `workBuf`, and stream pointers are plausible.
3. Verify the frame loop returns normally and no illegal opcodes accumulate.
4. Add graphics with keyboard and song-end handling temporarily bypassed.
5. Inspect the status word at every helper return, not only `R0`.
6. Restore keyboard polling after reinitializing GPL console registers.
7. Test every mapper write with a breakpoint and confirm the CPU is executing
   from scratchpad before the write.
8. Re-enable song-end restart and keypress exit last.

This order separates file-format failures from workspace corruption, stale
condition flags, VDP timing, and unsafe bank-switch execution.
