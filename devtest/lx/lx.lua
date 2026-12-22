-- Runs the steps written by lxmame.py inside the MAME HP 200LX, one line per step, and exits after the last.
--   wait S            emulated seconds
--   mode N TIMEOUT    until the BIOS video mode (40:49) is N
--   settle S TIMEOUT  until the screen memory has stayed the same for S seconds
--   loaded TIMEOUT    until MicroWeb's status bar no longer says that a page is loading, then settle
--   status NAME       log the text of the status bar (general message and hover message)
--   key PORT|FIELD&PORT|FIELD   real keys, pressed in order and released together
--   type TEXT         MAME natural keyboard
--   snap NAME         LCD picture as NAME.png
--   dump NAME ADDR LEN   memory to NAME.bin (hex address, decimal length)
local m = manager.machine
local out = os.getenv("LX_OUT")
local mem = m.devices[":maincpu"].spaces["program"]
local screen = m.screens:at(1)
local HOLD, GAP = 0.15, 0.1

local steps = {}
for line in io.lines(os.getenv("LX_STEPS")) do
	local op, rest = line:match("^(%S+) ?(.*)$")
	if op then steps[#steps + 1] = { op = op, rest = rest } end
end

local function now() return m.time:as_double() end
local function screen_memory() return mem:read_range(0xb8000, 0xbbfff, 8) end
local function log(text) print(string.format("LX t=%.2f %s", now(), text)) end

local ops = {}

function ops.wait(s) return now() >= s.t0 + tonumber(s.rest) end

function ops.mode(s)
	local mode, timeout = s.rest:match("(%S+) (%S+)")
	if mem:read_u8(0x449) == tonumber(mode) then return true end
	if now() >= s.t0 + tonumber(timeout) then return true, "video mode " .. mode .. " never came up" end
end

function ops.settle(s)
	local quiet, timeout = s.rest:match("(%S+) (%S+)")
	if s.checked and now() < s.checked + 0.1 then return false end
	s.checked = now()
	local current = screen_memory()
	if current ~= s.last then
		s.last, s.since = current, now()
	end
	if now() >= s.since + tonumber(quiet) then return true end
	if now() >= s.t0 + tonumber(timeout) then return true, "screen kept changing" end
end

-- The status bar node keeps two 100 byte messages, each with "..." and a zero at its end whatever the text,
-- which is enough to find it in memory
local status_at
local function status_messages()
	if not status_at then
		local ram = {}
		for a = 0x1000, 0x9efff, 0x1000 do ram[#ram + 1] = mem:read_range(a, a + 0xfff, 8) end
		ram = table.concat(ram)
		local pos = 1
		while true do
			pos = ram:find("...\0", pos, true)
			if not pos then break end
			if pos > 96 and ram:sub(pos + 100, pos + 103) == "...\0" then status_at = 0x1000 + pos - 1 - 96 end
			pos = pos + 1
		end
		if not status_at then return end
	end
	local general = mem:read_range(status_at, status_at + 99, 8):match("^[^%z]*")
	local hover = mem:read_range(status_at + 100, status_at + 199, 8):match("^[^%z]*")
	return general, hover
end

function ops.loaded(s)
	if s.checked and now() < s.checked + 0.1 then return false end
	s.checked = now()
	local general = status_messages()
	local busy = not general or general:find("content...", 1, true) or general:find("server...", 1, true)
		or general:find("images...", 1, true)
	local current = screen_memory()
	if busy or current ~= s.last then
		s.last, s.since = current, now()
	end
	if now() >= s.since + 1 then return true end
	if now() >= s.t0 + tonumber(s.rest) then return true, "page never finished loading: " .. tostring(general) end
end

function ops.status(s)
	local general, hover = status_messages()
	print("LXSTATUS " .. s.rest .. "|" .. tostring(general) .. "|" .. tostring(hover))
	return true
end

function ops.key(s)
	if not s.fields then
		s.fields = {}
		for port, field in s.rest:gmatch("([^|&]+)|([^&]+)") do
			s.fields[#s.fields + 1] = m.ioport.ports[port].fields[field]
		end
		s.down = 0
	end
	while s.down < #s.fields and now() >= s.t0 + s.down * GAP do
		s.down = s.down + 1
		s.fields[s.down]:set_value(1)
	end
	local released = s.t0 + (#s.fields - 1) * GAP + HOLD
	if not s.up and now() >= released then
		for _, f in ipairs(s.fields) do f:set_value(0) end
		s.up = true
	end
	return now() >= released + GAP
end

function ops.type(s)
	if not s.posted then
		m.natkeyboard:post(s.rest)
		s.posted = true
		return false
	end
	return not m.natkeyboard.is_posting and now() >= s.t0 + 0.3
end

function ops.snap(s)
	screen:snapshot(out .. "/" .. s.rest .. ".png")
	return true
end

function ops.dump(s)
	local name, addr, len = s.rest:match("(%S+) (%x+) (%d+)")
	addr, len = tonumber(addr, 16), tonumber(len)
	local f = io.open(out .. "/" .. name .. ".bin", "wb")
	for i = 0, len - 1, 4096 do
		f:write(mem:read_range(addr + i, addr + math.min(i + 4096, len) - 1, 8))
	end
	f:close()
	return true
end

local i, finished = 1, false
emu.register_frame_done(function()
	while not finished do
		local s = steps[i]
		if not s then
			finished = true
			log("END")
			m:exit()
			return
		end
		s.t0 = s.t0 or now()
		local done, problem = ops[s.op](s)
		if problem then log("PROBLEM step " .. i .. " (" .. s.op .. "): " .. problem) end
		if not done then return end
		log("step " .. i .. " " .. s.op .. " " .. s.rest)
		i = i + 1
	end
end)
