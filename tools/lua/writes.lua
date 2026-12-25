-- Scenarios with TOUR (cfg/scenarios.json, tools/pclockstep.py): writes to main memory after given logic frames. WRITES = "<logic frame>:<address>=<byte>,... <logic frame>:..." (hex but for the frame).
-- TAPS = "BBDL..." (optional): from the first write on no random input, but one button after the other (B, Down, Up, Left, Right), each for HOLD logic frames,
-- one every PERIOD logic frames. Counted in logic frames, so that a tap meets the same step of a conversation whatever a load takes.
-- Printed as "LP <logic frame> <address> <byte>" (as tools/lua/steps.lua): the program does the same after the same frame's fingerprint. From the first write on random input presses Start no more.
local at, n, first = {}, 0, nil
local TAP = {B = "b", D = "down", U = "up", L = "left", R = "right"}
for f, list in string.gmatch(WRITES, "(%d+):(%S+)") do
  local t = {}
  for a, v in string.gmatch(list, "(%x+)=(%x+)") do t[#t + 1] = {tonumber(a, 16), tonumber(v, 16)} end
  at[tonumber(f)] = t; first = math.min(first or tonumber(f), tonumber(f))
end
local function write()
  n = n + 1
  if not at[n] then return end
  START_EVERY = 0
  if TAPS then INPUT = 0 end
  for _, w in ipairs(at[n]) do
    emu.write(w[1], w[2], emu.memType.snesWorkRam)
    print(string.format("LP %d %05X %02X", n, w[1], w[2]))
  end
end
for a in string.gmatch(WAITS, "%x+") do
  a = tonumber(a, 16)
  for _, m in ipairs({a, a & 0x7FFFFF}) do emu.addMemoryCallback(write, emu.callbackType.exec, m, m, emu.cpuType.snes, emu.memType.snesMemory) end
end
if TAPS then
  emu.addEventCallback(function()
    if n < first then return end
    local k, inp = (n - first) // PERIOD, {}
    if (n - first) % PERIOD < HOLD and k < #TAPS then inp[TAP[string.sub(TAPS, k + 1, k + 1)]] = true end
    emu.setInput(inp, 0, 0)
  end, emu.eventType.inputPolled)
end
