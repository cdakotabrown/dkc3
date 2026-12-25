-- after https://github.com/cdakotabrown/umihara-kawase, commit b417c6f (MIT, licences/umihara-kawase.txt)
-- Headless code/data-log capture (run by tools/cdl.py on top of random_input.lua): plays until FRAMES, then dumps the log of the ROM as
-- "CDL <offset> <hex>" lines, 4096 bytes each, blocks of zeros left out, "CDLEND <blocks printed> <size>" at the end.
-- 4 MiB in one callback is more than Mesen's time limit for a script allows, so the dump runs over the last frames.
local CH, PER, cdl, off, blocks = 4096, 16, nil, 0, 0
local LAST = 72                                  -- 64 frames of dumping and some to spare
onFrame(function()
  if frame < FRAMES - LAST then return end
  if not cdl then cdl = emu.getCdlData(emu.memType.snesPrgRom); return end
  local n = #cdl + 1
  for _ = 1, PER do
    if off >= n then
      if blocks then print(string.format("CDLEND %d %X", blocks, n)); blocks = nil end
      return
    end
    local t, any = {}, false
    for i = off, off + CH - 1 do local v = cdl[i]; if v ~= 0 then any = true end; t[#t + 1] = string.format("%02x", v) end
    if any then print(string.format("CDL %06x ", off) .. table.concat(t)); blocks = blocks + 1 end
    off = off + CH
  end
end)
