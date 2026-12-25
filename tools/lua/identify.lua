-- What the cartridge does, for docs/ROM.md: where each NMI finds the program (the return address on the stack), how often the two known waits
-- are reached, what is sent to the sound CPU (at $B28485: target $1D, words $1F, source [$1A]), sizes of the memories.
local W, S = emu.memType.snesWorkRam, emu.memType.snesMemory
local function w16(a) return emu.read(a, W, false) | emu.read(a + 1, W, false) << 8 end
print(string.format("SIZES rom %X sram %X wram %X", emu.getMemorySize(emu.memType.snesPrgRom), emu.getMemorySize(emu.memType.snesSaveRam), emu.getMemorySize(W)))
local at, first, nmis, waits = {}, {}, 0, {}
local function exec(a, fn)
  emu.addMemoryCallback(function() local ok, e = pcall(fn); if not ok then print("LUAERR " .. tostring(e)) end end, emu.callbackType.exec, a, a, emu.cpuType.snes, S)
end
local function nmi()
  local sp = emu.getState()["cpu.sp"]
  local pc = string.format("%02X%04X sp %04X", w16(sp + 4) & 0xFF, w16(sp + 2), sp + 4)
  nmis = nmis + 1; at[pc] = (at[pc] or 0) + 1; first[pc] = first[pc] or frame
end
exec(0x80CA49, nmi)
for _, a in ipairs({0x808397, 0x8083BD}) do waits[a] = 0; exec(a, function() waits[a] = waits[a] + 1 end) end
local ups = 0
exec(0xB28485, function()
  ups = ups + 1
  if ups <= 40 then print(string.format("UPLOAD frame %d to %04X words %04X from %02X%04X", frame, w16(0x1D), w16(0x1F), emu.read(0x1C, W, false), w16(0x1A))) end
end)
exec(0xB28273, function() print("IPL frame " .. frame) end)
onFrame(function()
  if frame ~= FRAMES - 1 then return end
  print("NMIS " .. nmis .. " UPLOADS " .. ups)
  for a, n in pairs(waits) do print(string.format("WAITS %06X %d", a, n)) end
  local t = {}
  for pc, n in pairs(at) do t[#t + 1] = {pc, n} end
  table.sort(t, function(a, b) return a[2] > b[2] end)
  print("PLACES " .. #t)
  for i = 1, math.min(#t, 14) do print(string.format("NMI_AT %s %d first %d", t[i][1], t[i][2], first[t[i][1]])) end
end)
