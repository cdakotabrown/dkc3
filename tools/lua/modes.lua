-- What the picture chip is asked to do: each distinct (BGMODE, SETINI, HDMAEN, CGWSEL&3, M7SEL) with its first frame, HDMA targets, IRQ use,
-- brightness writes, and the waits (exec at the wai loops). One line for each new thing.
local S = emu.memType.snesMemory
local seen = {}
local function once(k, extra) if not seen[k] then seen[k] = true; print("NEW " .. k .. " frame " .. frame .. (extra or "")) end end
local function hook(reg, name, fn)
  for _, b in ipairs({0, 0x800000}) do
    emu.addMemoryCallback(function(a, v) once(string.format("%s %s", name, fn and fn(v) or string.format("%02X", v))) end, emu.callbackType.write, b + reg, b + reg, emu.cpuType.snes, S)
  end
end
hook(0x2105, "BGMODE"); hook(0x2133, "SETINI"); hook(0x420C, "HDMAEN"); hook(0x4200, "NMITIMEN"); hook(0x211A, "M7SEL")
hook(0x2101, "OBSEL"); hook(0x2106, "MOSAIC", function(v) return v ~= 0 and "on" or "off" end)
hook(0x2130, "CGWSEL"); hook(0x420D, "MEMSEL")
for ch = 0, 7 do hook(0x4301 + ch * 16, "DMA" .. ch .. " target 21xx") end
local WAIT = {}
for a in string.gmatch(WAITS or "", "%x+") do WAIT[#WAIT + 1] = tonumber(a, 16) end
for _, a in ipairs(WAIT) do
  for _, m in ipairs({a & 0x7FFFFF, a | 0x800000}) do
    emu.addMemoryCallback(function() once(string.format("WAIT %06X", m)) end, emu.callbackType.exec, m, m, emu.cpuType.snes, S)
  end
end
