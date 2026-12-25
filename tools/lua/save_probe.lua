-- The battery memory proven on the original: lets it save (a stub in unused RAM calls $BBC5AB in place of one frame's logic), and compares what is then in the
-- file with what was in the game's memory. Three files, three modes. Then its own test ($BBC53A) on good and on spoiled files. docs/loader.md
-- SPOIL=<offset> expects a wrong value there, to see that the comparison can fail.
-- tools/mesen.py tools/lua/save_probe.lua --frames 3000 --set LEVEL=3
local W, S, B = emu.memType.snesWorkRam, emu.memType.snesMemory, emu.memType.snesSaveRam
local STUB, RESULT, START = 0x1E00, 0x1E40, 1800
local function rb(a) return emu.read(a, W, false) end
local function r(a) return rb(a) | rb(a + 1) << 8 end
local function w(a, v) emu.write(a, v & 0xFF, W); emu.write(a + 1, v >> 8 & 0xFF, W) end
local function sb(a) return emu.read(a - 0xB06000, B, false) end
local function sw(a) return sb(a) | sb(a + 1) << 8 end
local FILES = {[0] = 0xB06008, 0xB062B0, 0xB06558}
local SIZE, PART = 0x2A8, 0x14E
local good, bad, saves, tests = 0, 0, 0, 0
local function check(what, got, want)
  if got == want then good = good + 1 else bad = bad + 1; print(string.format("DIFFERS %s: %X, expected %X", what, got, want)) end
end
-- {offset in a part, address in $7E, bytes, step in memory}
local FIELDS = {{0x00, 0xD5, 4, 1}, {0x04, 0x0904, 1, 1}, {0x05, 0x08CC, 3, 2}, {0x08, 0xD3, 1, 1}, {0x09, 0x08C2, 2, 1}, {0x0B, 0x08C4, 2, 1}, {0x0D, 0x5972, 0xA0, 1},
  {0xAD, 0x06B1, 2, 1}, {0xAF, 0x06AB, 2, 1}, {0xB1, 0x06A9, 2, 1}, {0xB3, 0x08A4, 1, 1}, {0xB4, 0x08D2, 0x30, 1}, {0xE4, 0x060B, 2, 1}}
local STORES = {{0xD1, 8}, {0x064A, 0x2BD}, {0x5972, 0xA0}}      -- what a contest keeps for each player at $7E5000 / $7E5365
local function stored(player, a)                                  -- where the store has the byte of address a
  local at = player == 0 and 0x5000 or 0x5365
  for _, m in ipairs(STORES) do
    if a >= m[1] and a < m[1] + m[2] then return at + a - m[1] end
    at = at + m[2]
  end
  return a                                                        -- not kept for each player: $060B
end
local function stub(code)
  local old = r(0x24)
  for i, b in ipairs(code) do emu.write(STUB + i - 1, b, W) end
  for i, b in ipairs({0xA9, old & 0xFF, old >> 8, 0x85, 0x24, 0x6C, 0x24, 0x00}) do emu.write(STUB + #code + i - 1, b, W) end
  w(0x24, STUB)
end
local function sums(file)
  local s, x = 0, 0
  for i = 6, 0x2A0, 2 do local v = sw(file + i); s = (s + v) & 0xFFFF; x = x ~ v end
  return s, x
end
local function snapshot() local t = {}; for i = 0, 0x7FF do t[i] = emu.read(i, B, false) end; return t end

local step, before, n, mode = 0, nil, 0, 0
local spoil = {{"as saved", nil, 1}, {"a byte of the first part", 0x100, 0}, {"a byte of the second part", 0x2A1, 0}, {"the mark", 4, 0}, {"the sum", 0, 0}, {"a byte behind the summed part", 0x2A2, 1}}
local k, spoiled = 0, nil
-- $808611, right before "jmp ($0024)": between two frames' logic, so that the game's own code does not run between filling and saving
local last, calls = -1, -1
emu.addMemoryCallback(function()
  if frame == last then return end
  last = frame
  if calls < 0 then for a = STUB, STUB + 0x5F do if rb(a) ~= 0 then print(string.format("RAM $%04X is in use", a)) end end end
  if frame < START then return end
  calls = calls + 1                                               -- not by the frame number: a save takes longer than a frame
  if calls % 4 ~= 0 then return end
  local i = calls // 4
  if i < 18 then
    n, mode = i // 2 % 3, i // 6
    if i % 2 == 0 then                                            -- fill, save
      for a = 0x5972, 0x5A11 do emu.write(a, (a * 37 + i * 11) & 0xFF, W) end
      w(0x0611, n); w(0x060D, mode); w(0x060F, mode == 2 and 1 or 0)
      for p = 0, 1 do for _, m in ipairs(STORES) do for a = m[1], m[1] + m[2] - 1 do emu.write(stored(p, a), rb(a), W) end end end
      -- the player who waits has another number of coins, another flag set and another time
      emu.write(stored(0, 0x5980), 0x5A, W); emu.write(stored(0, 0x08CC), 0x21, W); emu.write(stored(0, 0xD6), 0x34, W)
      before = snapshot()
      stub({0x22, 0xAB, 0xC5, 0xBB})
      saving = true
    else
      local f = FILES[n]
      check("mark", sb(f + 4), mode == 2 and 0x53 or 0x52); check("mode", sb(f + 5), mode)
      local s, x = sums(f)
      check("sum", sw(f), s); check("exclusive or", sw(f + 2), x)
      for a = 0, 0x7FF do                                         -- nothing outside this file has changed
        local at = 0xB06000 + a
        if (at < f or at >= f + SIZE) and emu.read(a, B, false) ~= before[a] then check(string.format("$%06X outside file %d", at, n), emu.read(a, B, false), before[a]) end
      end
      saves = saves + 1
      print(string.format("file %d mode %d saved: %d right, %d wrong so far", n, mode, good, bad))
    end
  elseif i < 18 + 2 * 3 * #spoil then                             -- the original's own test
    local j = i - 18
    local file, what = j // 2 // #spoil, spoil[j // 2 % #spoil + 1]
    if j % 2 == 0 then
      if what[2] then spoiled = {FILES[file] - 0xB06000 + what[2]}; spoiled[2] = emu.read(spoiled[1], B, false); emu.write(spoiled[1], spoiled[2] ~ 0x40, B) end
      w(RESULT, 0xEEEE)
      stub({0xA9, file, 0, 0x22, 0x3A, 0xC5, 0xBB, 0xA9, 0, 0, 0x2A, 0x8D, RESULT & 0xFF, RESULT >> 8})      -- lda #file; jsl; lda #0; rol; sta RESULT
    else
      tests = tests + 1
      check("file " .. file .. " tested with " .. what[1] .. (what[2] and " changed" or ""), r(RESULT), what[3])
      if spoiled then emu.write(spoiled[1], spoiled[2], B); spoiled = nil end
    end
  elseif not finished then finished = true; print(string.format("SAVE %d saves, %d tests of a file, %d comparisons, %d wrong", saves, tests, good + bad, bad)) end
end, emu.callbackType.exec, 0x808611, 0x808611, emu.cpuType.snes, S)
-- right behind the jsl: the game's memory is still what was saved
emu.addMemoryCallback(function()
  if not saving then return end
  saving = false
  local f = FILES[n]
  for part = 0, mode == 2 and 1 or 0 do
    for _, d in ipairs(FIELDS) do
      for j = 0, d[3] - 1 do
        local a = d[2] + j * d[4]
        -- contest: player 2 (turn 1) is playing, player 1 is in the store
        if mode == 2 and part == 0 then a = stored(0, a) end
        check(string.format("file %d mode %d part %d +$%02X", n, mode, part + 1, d[1] + j), sb(f + 6 + part * PART + d[1] + j), rb(a) ~ (SPOIL == d[1] + j and 1 or 0))
      end
    end
  end
end, emu.callbackType.exec, 0x800000 + STUB + 4, 0x800000 + STUB + 4, emu.cpuType.snes, S)
