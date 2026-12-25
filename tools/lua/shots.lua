-- taken over from https://github.com/cdakotabrown/umihara-kawase, commit b417c6f (MIT, licences/umihara-kawase.txt)
-- Screenshots at given frames (run via tools/mesen.py --set 'SHOTS="300,600"'): "SHOT <frame> <png hex>".
-- tools/shots.py turns them into build/shots/seed<N>_<frame>.png.
SHOTS = SHOTS or "300"
local want = {}
for f in string.gmatch(SHOTS, "[^,]+") do want[tonumber(f)] = true end
onFrame(function()
  if want[frame] then
    local png = emu.takeScreenshot()
    print("SHOT " .. frame .. " " .. (png:gsub(".", function(c) return string.format("%02X", c:byte()) end)))
  end
end)
