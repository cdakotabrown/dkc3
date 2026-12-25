-- Tool check: the emulator runs a script, and runs are repeatable. Prints a hash of all WRAM at frame HASH_AT.
HASH_AT = HASH_AT or 1000
onFrame(function()
  if frame == 60 then print("HELLO frame 60") end
  if frame == HASH_AT then
    local h = 0
    for i = 0, 0x1FFFF do h = (h * 31 + emu.read(i, emu.memType.snesWorkRam, false)) & 0xFFFFFFFF end
    local s = 0
    for i = 0, 0x7FF do s = (s * 31 + emu.read(i, emu.memType.snesSaveRam, false)) & 0xFFFFFFFF end
    print(string.format("HASH %d WRAM %08X SRAM %08X", frame, h, s))
  end
end)
