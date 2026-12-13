# VGMComp2 TI music player

`tiSNonly.asm` is derived from Tursi's VGMComp2 `Players/ti_raw/tiSNonly.asm`
music-only 60 Hz player. VGMComp2 releases this player to the public domain.

The local changes assign the 88-byte player state to the TI scratchpad used
only during attract mode and move the playback workspace to `>83E0`. The
original project is available at <https://github.com/tursilion/vgmcomp2>.
