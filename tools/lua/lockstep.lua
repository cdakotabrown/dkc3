-- The original's side of the lockstep comparison (tools/pclockstep.py). At the instruction before every wai, where a frame's logic is over:
--   LS <n> <video frame> <hash of $7E0000-$7E1FFF> [<hash of $7E2000-$7FFFFF> <VRAM> <CGRAM> <OAM> <SRAM>]     (the big ones every FULL_EVERY)
--   TM <n> <line> <h clocks> <frame>      where the beam is
-- and JOY <pad 1> <pad 2> whenever the game reads JOY1L ($4218): the program is given exactly these.
-- WAITS: those addresses (build/logic_done.json; Mesen calls a hook on the wai itself for every cycle of the sleep). DUMP_AT=n: "DUMP <hex>" of low WRAM at logic frame n; FULL_DUMP=1: all of WRAM, VRAM, ...
-- SHOT_AT / SHOT_EVERY: the next completed picture after those logic frames.
FULL_EVERY = FULL_EVERY or 30
DUMP_AT = DUMP_AT or -1
local W, V, C, O, SR = emu.memType.snesWorkRam, emu.memType.snesVideoRam, emu.memType.snesCgRam, emu.memType.snesSpriteRam, emu.memType.snesSaveRam
local rd = emu.read
local rd32 = emu.read32
local function hash(mt, from, to)                -- 32-bit words, low byte first: every byte counts, a quarter of the calls
  local h = 0
  for i = from, to, 4 do h = (h * 31 + rd32(i, mt, false)) & 0xFFFFFFFF end
  return h
end
local shotWant, shotPending = {}, nil
for f in string.gmatch(SHOT_AT or "", "[^,]+") do shotWant[tonumber(f)] = true end
SHOT_EVERY = SHOT_EVERY or 0
local n = 0
local function dump(tag, mt, len)
  local CH = 0x2000
  for off = 0, len - 1, CH do
    local t = {}
    for i = off, math.min(off + CH, len) - 1 do t[#t + 1] = string.format("%02X", rd(i, mt, false)) end
    print(string.format("%s %05X ", tag, off) .. table.concat(t))
  end
end
local function done()
  n = n + 1
  if shotWant[n] or (SHOT_EVERY > 0 and n % SHOT_EVERY == 0) then shotPending = shotPending or n end
  if n == DUMP_AT then dump("DUMP W", W, FULL_DUMP == 1 and 0x20000 or 0x2000)
    if FULL_DUMP == 1 then dump("DUMP V", V, 0x10000); dump("DUMP C", C, 0x200); dump("DUMP O", O, 0x220); dump("DUMP S", SR, 0x800) end
  end
  local line = string.format("LS %d %d %08X", n, frame, hash(W, 0, 0x1FFF))
  if n % FULL_EVERY == 0 then
    line = line .. string.format(" %08X %08X %08X %08X %08X", hash(W, 0x2000, 0x1FFFF), hash(V, 0, 0xFFFF), hash(C, 0, 0x1FF), hash(O, 0, 0x21F), hash(SR, 0, 0x7FF))
  end
  print(line)
  local st = emu.getState()
  print(string.format("TM %d %d %d %d", n, st["ppu.scanline"], st["memoryManager.hClock"], st["ppu.frameCount"]))
end
local S = emu.memType.snesMemory
local function joy()
  local r = function(a) return emu.read(a, S, false) end
  print(string.format("JOY %04X %04X", r(0x4218) | r(0x4219) << 8, r(0x421A) | r(0x421B) << 8))
end
-- in every bank that shows the registers: code in bank $B6 reads $4217 as a word, which takes $4218 along ($B69459)
for b = 0, 0xBF do if b < 0x40 or b >= 0x80 then emu.addMemoryCallback(joy, emu.callbackType.read, (b << 16) + 0x4218, (b << 16) + 0x4218, emu.cpuType.snes, S) end end
for a in string.gmatch(WAITS, "%x+") do
  a = tonumber(a, 16)
  for _, m in ipairs({a, a & 0x7FFFFF}) do emu.addMemoryCallback(done, emu.callbackType.exec, m, m, emu.cpuType.snes, S) end    -- the first wait after reset runs in bank $00
end
-- At endFrame the picture chip's buffer is the frame just drawn; getScreenBuffer() reads it at once (takeScreenshot races with the video
-- thread). "SHOT <n> <pixels> <hex RGB24>", 256 x 239, or 512 x 478 when the frame had hi-res lines.
emu.addEventCallback(function()
  if not shotPending then return end
  local buf = emu.getScreenBuffer()
  local t = {}
  for i = 1, #buf do t[i] = string.format("%06X", buf[i]) end
  print("SHOT " .. shotPending .. " " .. #buf .. " " .. table.concat(t))
  shotPending = nil
end, emu.eventType.endFrame)
