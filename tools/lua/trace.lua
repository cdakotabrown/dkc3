-- Every instruction with its clock between two moments: "T <pc> <line> <h> A X Y S D B P". FROM/TO: video frames (frame counter of the prelude).
FROM = FROM or 0; TO = TO or 0; LIMIT = LIMIT or 3000
local n, on = 0, false
local function cb(addr)
  if not on or n >= LIMIT then return end
  n = n + 1
  local s = emu.getState()
  print(string.format("T %06X %d %d A%04X X%04X Y%04X S%04X D%04X B%02X P%02X", addr, s["ppu.scanline"], s["memoryManager.hClock"], s["cpu.a"], s["cpu.x"], s["cpu.y"], s["cpu.sp"], s["cpu.d"], s["cpu.dbr"], s["cpu.ps"]))
end
emu.addMemoryCallback(cb, emu.callbackType.exec, 0x000000, 0xFFFFFF, emu.cpuType.snes, emu.memType.snesMemory)
onFrame(function() on = frame >= FROM and frame < TO end)
