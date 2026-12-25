-- The sound CPU's state, behind lockstep.lua (tools/pclockstep.py --apu N): every N video frames at line 0
--   APU <frame> <hash of its RAM> <hash of the DSP registers> <hash of the echo buffer> <hash of the RAM that has never been echo buffer>
-- RAM without the I/O registers ($F0-$FF) and the echo buffer (counted apart: the DSP writes it), DSP registers without ENVX and OUTX.
-- APU_DUMP=n: "APUDUMP <hex of RAM and registers>" at that frame. pc/src/main.c prints the same.
local A, D = emu.memType.spcRam, emu.memType.spcDspRegisters
APU_DUMP = APU_DUMP or -1
local was = {}                                    -- blocks of 4 bytes, looked at once a frame
emu.addEventCallback(function()
  local f = emu.getState()["ppu.frameCount"]
  if f == APU_DUMP then
    local t = {}
    for i = 0, 0xFFFF do t[#t + 1] = string.format("%02X", emu.read(i, A, false)) end
    for i = 0, 0x7F do t[#t + 1] = string.format("%02X", emu.read(i, D, false)) end
    print("APUDUMP " .. table.concat(t))
  end
  local delay = emu.read(0x7D, D, false) & 15
  local echo = emu.read(0x6D, D, false) << 8
  local stop = echo + (delay > 0 and delay * 2048 or 4)
  if emu.read(0x6C, D, false) & 0x20 == 0 then for i = echo, stop - 1, 4 do was[(i & 0xFFFF) >> 2] = true end end
  if f % APU_LOG ~= 0 then return end
  local hr, he, hd, hn = 0, 0, 0, 0
  for i = 0, 0xFFFF do
    if i < 0xF0 or i > 0xFF then
      local v = emu.read(i, A, false)
      if not was[i >> 2] then hn = (hn * 31 + v) & 0xFFFFFFFF end
      if (i >= echo and i < stop) or (stop > 0x10000 and i < stop - 0x10000) then he = (he * 31 + v) & 0xFFFFFFFF else hr = (hr * 31 + v) & 0xFFFFFFFF end
    end
  end
  for i = 0, 0x7F do if i & 15 ~= 8 and i & 15 ~= 9 then hd = (hd * 31 + emu.read(i, D, false)) & 0xFFFFFFFF end end
  print(string.format("APU %d %08X %08X %08X %08X", f, hr, hd, he, hn))
end, emu.eventType.startFrame)
