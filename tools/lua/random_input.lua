-- taken over from https://github.com/cdakotabrown/umihara-kawase, commit b417c6f (MIT, licences/umihara-kawase.txt)
-- copied by way of ../dkc3; its jump into a level (LEVEL) belongs to that game and is left out
-- Shared prelude prepended by tools/mesen.py: seeded pseudo-random joypad input, a frame counter,
-- and the FRAMES stop. Globals in: SEED, FRAMES, INPUT (0 = no input at all, e.g. to watch attract mode),
-- SCRIPT = "frame:btn+btn,frame:btn,..." (each press held 2 frames; random input pauses until the last one),
-- SELECT = 1 (random input may press Select too), POKES = "75=1,1942=1" (WRAM offset=byte, rewritten at the start of every frame from POKE_FROM on). Globals out: frame (frames completed so far),
-- onFrame(fn) to run fn() at the end of every frame.
SEED = SEED or 1
FRAMES = FRAMES or 20000
local state = SEED
local function rnd() state = (state * 1103515245 + 12345) % 2147483648; return state >> 16 end      -- the low bits repeat every 4 calls: with 12 calls a round all rounds were the same
frame = 0
local held, holdLeft = {}, 0
local BUTTONS = {"a","b","x","y","l","r","up","down","left","right"}
if SELECT == 1 then BUTTONS[#BUTTONS + 1] = "select" end
INPUT = INPUT or 1
START_EVERY = START_EVERY or 180   -- random input taps Start this often (frames); 0 = never
local script, scriptEnd = {}, -1
for f, btns in string.gmatch(SCRIPT or "", "(%d+):([%w+]+)") do
  local t = {}
  for b in string.gmatch(btns, "[^+]+") do t[b] = true end
  script[tonumber(f)] = t; script[tonumber(f) + 1] = t
  scriptEnd = math.max(scriptEnd, tonumber(f) + 1)
end
emu.addEventCallback(function()
  if frame <= scriptEnd then emu.setInput(script[frame] or {}, 0, 0) return end
  if INPUT == 0 then return end
  if holdLeft <= 0 then
    held = {}
    for _, b in ipairs(BUTTONS) do if rnd() % 4 == 0 then held[b] = true end end
    if held.up and held.down then held.down = nil end
    if held.left and held.right then held.right = nil end
    if RIGHT == 1 and rnd() % 4 ~= 0 then held.left = nil; held.right = true; held.y = true end
    holdLeft = 4 + rnd() % 30
  end
  holdLeft = holdLeft - 1
  local inp = {}
  for k, v in pairs(held) do inp[k] = v end
  if START_EVERY > 0 and frame % START_EVERY < 3 then inp.start = true end
  emu.setInput(inp, 0, 0)
end, emu.eventType.inputPolled)
-- LEVEL = n: the first time a game that is no demonstration ($0523) has loaded the map and is about to run it ($4E/$50 = $B4B179), it goes to level n instead
-- ($C0 = n, $4E/$50 = $808493). Pokes just after "stx $50" / "stz $54", so that the PC program can do the same thing at the same place
-- (pc/src/main.c hook_mode_change). The map must have loaded: the sound of choosing a game (07 69) sends the sound driver astray 13 frames later unless the map's own sound data arrive first (docs/TRAPS.md).
-- Rooms (kind 2 in the level's record: 80-160) have no song of their own and keep the one that plays. Entered without one they hang when they are left, in the
-- original, too: so level 41 is loaded first and, before its first frame, the room.
-- RIGHT = 1: random input leans to the right and runs.
if LEVEL then
  local W, done = emu.memType.snesWorkRam, false
  local first = LEVEL
  local rec = emu.read16(0x3D0000 + 2 * LEVEL, emu.memType.snesPrgRom, false)              -- the level's record, bank $FD; its first word is the kind
  local kind = emu.read16(0x3D0000 + rec, emu.memType.snesPrgRom, false)
  if kind == 2 or kind == 5 then first = 41 end                                             -- a room (80-160) or the sideshow (77): no song of its own
  if kind == 6 then first = LEVEL + 27 end                                                  -- 26-28: the level whose fifth exit leads there (53-55), as the game's own way
  local function r(a) return emu.read(a, W, false) end
  local function jump()
    if done or r(0x523) ~= 0 or r(0x4E) ~= 0x79 or r(0x4F) ~= 0xB1 or r(0x50) ~= 0xB4 then return end
    done = true
    START_EVERY = 0                                  -- in a level Start is the pause
    emu.write(0xC0, first & 0xFF, W); emu.write(0xC1, first >> 8, W)
    emu.write(0x4E, 0x93, W); emu.write(0x4F, 0x84, W); emu.write(0x50, 0x80, W)
    print("LEVEL " .. LEVEL .. " at frame " .. frame)
  end
  -- the level with a song has loaded: before its first frame, the room
  local function room()
    if not done or first == LEVEL or r(0x4E) ~= 0x76 or r(0x4F) ~= 0x80 or r(0x50) ~= 0xB3 then return end
    first = LEVEL
    emu.write(0xC0, LEVEL & 0xFF, W); emu.write(0xC1, LEVEL >> 8, W)
    emu.write(0x4E, 0x93, W); emu.write(0x4F, 0x84, W); emu.write(0x50, 0x80, W)
  end
  for _, a in ipairs({0x808397, 0x8083BD}) do emu.addMemoryCallback(room, emu.callbackType.exec, a, a, emu.cpuType.snes, emu.memType.snesMemory) end
  for _, a in ipairs({0x8083A1, 0x8083C9}) do emu.addMemoryCallback(jump, emu.callbackType.exec, a, a, emu.cpuType.snes, emu.memType.snesMemory) end
end
local pokes = {}
for a, v in string.gmatch(POKES or "", "(%x+)=(%x+)") do pokes[#pokes + 1] = {tonumber(a, 16), tonumber(v, 16)} end
POKE_FROM = POKE_FROM or 0
if #pokes > 0 then
  emu.addEventCallback(function()
    if frame >= POKE_FROM then
      for _, p in ipairs(pokes) do emu.write(p[1], p[2], emu.memType.snesWorkRam) end
    end
  end, emu.eventType.startFrame)
end
local frameFns = {}
function onFrame(fn) frameFns[#frameFns + 1] = fn end
emu.addEventCallback(function()
  frame = frame + 1
  for _, fn in ipairs(frameFns) do
    local ok, err = pcall(fn)
    if not ok then print("LUAERR " .. tostring(err)) end
  end
  if frame >= FRAMES then emu.stop(0) end
end, emu.eventType.endFrame)
-- hex dump helper: one line "<tag> <hex>" of memory [0, n) of memType mt
function hexdump(tag, mt, n)
  local t = {}
  for i = 0, n - 1 do t[#t + 1] = string.format("%02X", emu.read(i, mt, false)) end
  print(tag .. " " .. table.concat(t))
end
