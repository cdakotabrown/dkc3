-- A scenario as a list of steps (cfg/scenarios.json "STEPS", joined with ";"), run behind lockstep.lua, one look at it after each logic frame:
--   wait N | until COND [max]             let time pass (max: logic frames, default 3000; then the scenario has failed)
--   press BTNS | hold BTNS N | hold BTNS COND [max] | mash BTNS COND [max]          buttons joined with +, "2:" before them = pad 2
--   poke A=V ... | keep A=V ... | free    write to WRAM now (A|V: set bits, A~V: clear them) | after every logic frame | stop that
--   random N | randomright N | randomright COND [max]      pads as random_input.lua makes them
--   leave EXIT                            out of a level by writing what its ways out write (docs/world.md, "Leaving a level"): EXIT 0000 the level is done,
--                                         0001 ... exit n, FFFF a life is lost, FFFE to the map. Not played: the write is said as such in docs/parity.md
--   want COND | say TEXT | show A ...     must be true now | a place that was reached | print words ("s" before A: battery memory)
--   remember A | changed A [max]          keep the word at A | wait until the word at A is another one than the one kept ("s" before A: battery memory)
--   spoil A ...                           the battery memory that is handed on (SRAMEND) has bit 6 of these bytes turned over: a damaged saved game for the
--                                         scenario that starts from this one (SRAM_FROM). The memory of this run itself is not touched
--   @name                                 the steps of another scenario (tools/pclockstep.py puts them in)
-- A: hex offset in WRAM; in a COND "s" before it = offset in the battery memory. V: 2 hex digits a byte, 4 a word. COND: A=V A!=V A<V A>V, A/M=V with a mask first, joined with &.
-- (DKC3: the map's tour and "win" of the DKC2 version are gone, their addresses belonged to that game; `leave` writes this game's.)
-- Writes are printed as "LP <logic frame> <address> <byte>": the program does the same after the same frame's fingerprint. "STEPS DONE" is the last
-- line of a scenario that got to its end, with "SRAMEND <hex>": the battery memory for a scenario that starts from it (SRAM_HEX).
local W, SR, S = emu.memType.snesWorkRam, emu.memType.snesSaveRam, emu.memType.snesMemory
local n, k, t, steps, kept, spoiled = 0, 1, 0, {}, {}, {}
local remembered
local pads = {{}, {}}
for s in string.gmatch(STEPS, "[^;]+") do
  local w = {}
  for x in string.gmatch(s, "%S+") do w[#w + 1] = x end
  if #w > 0 then w.text = s; steps[#steps + 1] = w end
end
local function peek(a, size, mt) mt = mt or W; local v = emu.read(a, mt, false); if size == 2 then v = v | emu.read(a + 1, mt, false) << 8 end; return v end
local function cond(c)
  for one in string.gmatch(c, "[^&]+") do
    local sr, a, m, op, v = string.match(one, "^(s?)(%x+)/?(%x*)([!<>=]+)(%x+)$")
    if not a then error("condition: " .. one) end
    local x, y = peek(tonumber(a, 16), #v > 2 and 2 or 1, sr == "s" and SR or W), tonumber(v, 16)
    if m ~= "" then x = x & tonumber(m, 16) end
    if not ((op == "=" and x == y) or (op == "!=" and x ~= y) or (op == "<" and x < y) or (op == ">" and x > y)) then return false end
  end
  return true
end
local function poke(kv)
  local a, op, v = string.match(kv, "^(%x+)([=|~])(%x+)$")
  if not a or #v > 4 then error("poke: " .. kv) end
  a = tonumber(a, 16)
  for i = 1, #v > 2 and 2 or 1 do
    local b = tonumber(v, 16) >> (8 * (i - 1)) & 0xFF
    if op == "|" then b = peek(a + i - 1, 1) | b elseif op == "~" then b = peek(a + i - 1, 1) & ~b end
    emu.write(a + i - 1, b, W)
    print(string.format("LP %d %05X %02X", n, a + i - 1, b))
  end
end
local function buttons(s)
  local p, r = 1, {}
  if string.sub(s, 1, 2) == "2:" then p = 2; s = string.sub(s, 3) end
  for b in string.gmatch(s, "[^+]+") do r[b] = true end
  pads = {{}, {}}; pads[p] = r
end
local rs = SEED
local function rnd() rs = (rs * 1103515245 + 12345) % 2147483648; return rs >> 8 end
local left = 0
local function random(right)
  if left <= 0 then
    local h = {}
    for _, b in ipairs({"a", "b", "x", "y", "up", "down", "left", "right"}) do if rnd() % 4 == 0 then h[b] = true end end
    if h.up and h.down then h.down = nil end
    if h.left and h.right then h.right = nil end
    if right and rnd() % 4 ~= 0 then h.left = nil; h.right = true; h.y = true end
    pads = {h, h}; left = 4 + rnd() % 30                -- both pads: in a game of two the one whose turn it is counts
  end
  left = left - 1
end
local function leave(exit)                       -- what docs/world.md says a way out writes: $195B why, $05AF "leave now", $04EC
  poke("195B=" .. exit); poke("05AF=0001"); poke("04EC=00")
end
local function finish(text) print(text); emu.stop(0) end
local over = false
local function one()                               -- true: the step is done
  local w = steps[k]
  local v, max = w[1], 3000
  if v == "wait" then return t >= tonumber(w[2]) end
  if v == "until" then max = tonumber(w[3] or max); if cond(w[2]) then return true end
  elseif v == "press" then buttons(w[2]); if t >= 3 then pads = {{}, {}} end; return t >= 6
  elseif v == "hold" then
    buttons(w[2]); max = tonumber(w[4] or max)
    if tonumber(w[3]) and not string.find(w[3], "[=<>]") then if t >= tonumber(w[3]) then return true end; max = 1e9
    elseif cond(w[3]) then return true end
  elseif v == "mash" then
    buttons(w[2]); if t % 8 >= 3 then pads = {{}, {}} end; max = tonumber(w[4] or max)
    if cond(w[3]) then return true end
  elseif v == "poke" then for i = 2, #w do poke(w[i]) end; return true
  elseif v == "keep" then for i = 2, #w do kept[#kept + 1] = w[i] end; return true
  elseif v == "free" then kept = {}; return true
  elseif v == "random" or v == "randomright" then
    random(v == "randomright"); max = tonumber(w[3] or max)
    if tonumber(w[2]) then if t >= tonumber(w[2]) then return true end; max = 1e9 elseif cond(w[2]) then return true end
  elseif v == "leave" then leave(w[2]); return true
  elseif v == "remember" then local sr, a = string.match(w[2], "^(s?)(%x+)$"); remembered = peek(tonumber(a, 16), 2, sr == "s" and SR or W); return true
  elseif v == "changed" then
    local sr, a = string.match(w[2], "^(s?)(%x+)$"); max = tonumber(w[3] or max)
    if peek(tonumber(a, 16), 2, sr == "s" and SR or W) ~= remembered then return true end
  elseif v == "spoil" then for i = 2, #w do spoiled[tonumber(w[i], 16)] = 0x40 end; return true
  elseif v == "want" then if cond(w[2]) then return true end; max = -1
  elseif v == "say" then print("SAY " .. n .. " " .. w.text); return true
  elseif v == "show" then
    local r = {}
    for i = 2, #w do local sr, a = string.match(w[i], "^(s?)(%x+)$"); r[#r + 1] = string.format("%s:%04X", w[i], peek(tonumber(a, 16), 2, sr == "s" and SR or W)) end
    print("SHOW " .. n .. " " .. table.concat(r, " ")); return true
  else error("step: " .. w.text) end
  if t > max then over = true; finish(string.format("STEPFAIL %d step %d:%s", n, k, " " .. w.text)) end
  return false
end
local function step()
  n = n + 1
  if over then return end
  local ok, err = pcall(function()
    for _, kv in ipairs(kept) do poke(kv) end
    while one() do
      pads = {{}, {}}
      k = k + 1; t = 0
      if k > #steps then
        over = true
        local h = {}
        for i = 0, 0x7FF do h[#h + 1] = string.format("%02X", emu.read(i, SR, false) ~ (spoiled[i] or 0)) end
        print("SRAMEND " .. table.concat(h))
        finish("STEPS DONE " .. n)
        return
      end
    end
    t = t + 1
  end)
  if not ok then over = true; finish("STEPFAIL " .. n .. " " .. tostring(err)) end
end
for a in string.gmatch(WAITS, "%x+") do
  a = tonumber(a, 16)
  for _, m in ipairs({a, a & 0x7FFFFF}) do emu.addMemoryCallback(step, emu.callbackType.exec, m, m, emu.cpuType.snes, S) end    -- the first wait after reset runs in bank $00
end
-- the Mesen built here takes the port from the third argument (LuaApi::SetInput pads three to four and reads from the end)
emu.addEventCallback(function() emu.setInput(pads[1], 0, 0); if PADS == 2 then emu.setInput(pads[2], 0, 1) end end, emu.eventType.inputPolled)
-- What the game really reads from port 2: emu.read's peek at $421A gives the upper byte twice (Mesen2, InternalRegisters::Peek), so the second
-- number of lockstep.lua's JOY lines cannot be used. tools/pclockstep.py puts this one in its place.
if PADS == 2 then
  local low = 0
  for _, b in ipairs({0, 0x800000}) do
    emu.addMemoryCallback(function(_, v) low = v & 0xFF end, emu.callbackType.read, b + 0x421A, b + 0x421A, emu.cpuType.snes, S)
    emu.addMemoryCallback(function(_, v) print(string.format("JOY2 %04X", low | (v & 0xFF) << 8)) end, emu.callbackType.read, b + 0x421B, b + 0x421B, emu.cpuType.snes, S)
  end
end
if SRAM_HEX then
  emu.addMemoryCallback(function()
    for i = 0, 0x7FF do emu.write(i, tonumber(string.sub(SRAM_HEX, i * 2 + 1, i * 2 + 2), 16), SR) end
  end, emu.callbackType.exec, 0x0080C4, 0x0080C4, emu.cpuType.snes, S)
end
