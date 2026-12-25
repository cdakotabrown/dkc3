-- The original's pictures for tools/check_video.py. Counts logic frames as tools/lua/lockstep.lua does (WAITS), prints
--   JOY <pad 1> <pad 2>                         what the game read, for the program's replay
--   SHOT <n> <width> <rows> <hash of low WRAM at logic frame n> <k>, then a line "R <pixels as RRGGBB>" for each row, "=" if it is the row before
--   LOGIC <n>                                   at the end: how many logic frames there were
-- SHOT_FROM, SHOT_EVERY: which logic frames; the picture is the next one completed after it (k = 0), and with SHOT_SPAN = s also the s - 1 after
-- that one, whether the game's logic runs or not (loading). All 239 rows are printed (478 when it is hi-res).
SHOT_FROM = SHOT_FROM or 0
SHOT_EVERY = SHOT_EVERY or 50
SHOT_SPAN = SHOT_SPAN or 1
local W, S = emu.memType.snesWorkRam, emu.memType.snesMemory
local n, pending, state, k = 0, nil, 0, 0
local function hash()
  local h = 0
  for i = 0, 0x1FFF, 4 do h = (h * 31 + emu.read32(i, W, false)) & 0xFFFFFFFF end
  return h
end
for a in string.gmatch(WAITS, "%x+") do
  a = tonumber(a, 16)
  for _, m in ipairs({a, a & 0x7FFFFF}) do emu.addMemoryCallback(function()
    n = n + 1
    if not pending and n >= SHOT_FROM and n % SHOT_EVERY == 0 then pending = n; state = hash() end
  end, emu.callbackType.exec, m, m, emu.cpuType.snes, S) end    -- the first wait after reset runs in bank $00
end
local function joy()
  local r = function(a) return emu.read(a, S, false) end
  print(string.format("JOY %04X %04X", r(0x4218) | r(0x4219) << 8, r(0x421A) | r(0x421B) << 8))
end
-- in every bank that shows the registers: code in bank $B6 reads $4217 as a word, which takes $4218 along ($B69459)
for b = 0, 0xBF do if b < 0x40 or b >= 0x80 then emu.addMemoryCallback(joy, emu.callbackType.read, (b << 16) + 0x4218, (b << 16) + 0x4218, emu.cpuType.snes, S) end end
local hex = setmetatable({}, {__index = function(t, c) local s = string.format("%06X", c); t[c] = s; return s end})
onFrame(function()
  if pending then
    local buf = emu.getScreenBuffer()
    local w = #buf > 256 * 239 and 512 or 256
    local rows, last = #buf // w, nil
    print(string.format("SHOT %d %d %d %08X %d", pending, w, rows, state, k))
    local out = {}
    for y = 0, rows - 1 do
      local t, o = {}, y * w
      for x = 1, w do t[x] = hex[buf[o + x]] end
      local s = table.concat(t)
      out[#out + 1] = s == last and "=" or "R " .. s
      last = s
    end
    print(table.concat(out, "\n"))
    k = k + 1
    if k >= SHOT_SPAN then pending = nil; k = 0 end
  end
  if frame >= FRAMES then print("LOGIC " .. n) end
end)
