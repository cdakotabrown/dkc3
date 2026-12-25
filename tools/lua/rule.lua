-- Scenarios with RULE (cfg/scenarios.json): Lua that runs after each logic frame of the level and may write to main memory when something is reached: a hit on a boss that random play
-- never lands. It has n (logic frame), b(address), w(address), pokeb(address, value), pokew(address, value), pad("right+b") (held from now on instead of random input; "" = nothing), say(text) (shown in the result as "reached"), and state (a table that stays).
-- Each write is printed as "LP <logic frame> <address> <byte>": the program does the same after the same frame.
local n, W, state, was = 0, emu.memType.snesWorkRam, {}, 0
local function b(a) return emu.read(a, W, false) end
local function w(a) return b(a) | b(a + 1) << 8 end
local function pokeb(a, v) emu.write(a, v & 0xFF, W); print(string.format("LP %d %05X %02X", n, a, v & 0xFF)) end
local function pokew(a, v) pokeb(a, v); pokeb(a + 1, v >> 8) end
local function say(t) print("SAY " .. t) end
local held
local function pad(t)
  held = {}; INPUT = 0
  for x in string.gmatch(t, "%a+") do held[x] = true end
end
emu.addEventCallback(function() if held then emu.setInput(held, 0, 0) end end, emu.eventType.inputPolled)
local rule = assert(load("local n, b, w, pokeb, pokew, say, state, pad = ...\n" .. RULE))
local function done()
  n = n + 1
  local mode = b(0x50) << 16 | w(0x4E)
  if mode ~= was and (was == 0xB38076 or mode == 0xB38076) then say(string.format("%d: mode %06X after %06X", n, mode, was)) end
  was = mode
  if mode ~= 0xB38076 then return end                             -- only in a level's frame
  local ok, err = pcall(rule, n, b, w, pokeb, pokew, say, state, pad)
  if not ok then print("SAY LUAERR " .. tostring(err)); rule = function() end end
end
for a in string.gmatch(WAITS, "%x+") do
  a = tonumber(a, 16)
  for _, m in ipairs({a, a & 0x7FFFFF}) do emu.addMemoryCallback(done, emu.callbackType.exec, m, m, emu.cpuType.snes, emu.memType.snesMemory) end
end
