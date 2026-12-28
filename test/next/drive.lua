-- The harness's probe: it plays a list of steps, one line each, from the file SQUAD_STEPS.
--   wait N          N seconds of the machine's time
--   key TEXT        types TEXT as the harness does
--   hold K N        holds the key K (q a o p or space) for N frames
--   snap            a picture of the screen
--   until V N       until the byte of the variable V is N. V can be V+OFFSET
--   not V N         until it is not N
--   for WHAT        until the program waits for WHAT: number list value fire cursor unit cross
--                   between things order
--   tap K ...       taps keys, and waits each time until the program waits again
--   line N          takes line N of the list, from 1
--   last N          the same, from the end: 1 is the last line
--   put R C         the cursor goes to a place of the map, and the view with it
--   armour          takes the first armour for each unit
--   arm T N         gives each unit of side 0 the weapon T with N shots, in its hands
--   watch N         takes up to N pictures of the computer's turns, while something shows
--   sounds          from now on, compares the length of each sound with the original's formula
--   deploy          puts all units of the side on its start tiles
--   auto N          plays on by itself, always ending the turn, until turn N or the end of the game
--   show V ...      prints bytes of variables
--   poke V N        writes a byte
--   lua CODE        runs CODE, with get(V), put(V, N), at.V and mem
-- $NAME in a line is a variable of the shell. SQUAD_MAP is the link map. Variables are in main memory.
local pinesy = ...
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
at = {}
for l in io.lines(os.getenv("SQUAD_MAP")) do
    local n, a = l:match("^_?([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
local function address(v)
    local n, o = v:match("^([%w_]+)%+?(%d*)$")
    return assert(at[n], v .. " is not in the map") + (tonumber(o) or 0)
end
function get(v) return mem:read_u8(address(v)) end
function put(v, n) mem:write_u8(address(v), n) end
-- the scenario as it is in RAM: pages 48 to 50
function orig(a, n)
    local s = pinesy.ram_read(0x40000 + 48 * 0x2000 + a - 0xB621, n or 1)
    return n and s or s:byte()
end
-- writes the scenario while the program waits: it is at address 0 then
function set(a, v) mem:write_u8(a - 0xB621, v) end
local watch, watched = 0, 0
local lines = {}
for l in io.lines(os.getenv("SQUAD_STEPS")) do
    l = l:gsub("%$([%w_]+)", function(v) return assert(os.getenv(v), v .. " is not set") end)
    if l:match("%S") and not l:match("^#") then lines[#lines + 1] = l end
end
local keys = { q = { 2, 1 }, a = { 1, 1 }, o = { 5, 2 }, p = { 5, 1 }, space = { 7, 1 } }     -- line, mask
local function field(k)
    for _, f in pairs(m.ioport.ports[":LINE" .. keys[k][1]].fields) do
        if f.mask == keys[k][2] then return f end
    end
end
local function now() return m.time:as_double() end
local function frames(n) for _ = 1, n do coroutine.yield() end end
local kinds = { number = 1, list = 2, value = 3, fire = 4, cursor = 5, unit = 6, cross = 7, between = 8, things = 9, order = 10 }
local function wait_for(test, what)
    local t = now() + 60
    while not test() do
        if now() > t then error(what .. ": waits is " .. get("waits")) end
        coroutine.yield()
    end
end
local function tap(k)
    wait_for(function() return get("waits") ~= 0 end, "tap " .. k)
    frames(2)
    local f = field(k)
    f:set_value(1)
    frames(4)
    f:clear_value()
    frames(5)
end
local run = coroutine.create(function()
    while now() < 9 do coroutine.yield() end
    for i, l in ipairs(lines) do
        local what, rest = l:match("^(%S+)%s*(.*)$")
        print(string.format("harness: %.2f %s", now(), l))
        if what == "wait" then
            local t = now() + tonumber(rest)
            while now() < t do coroutine.yield() end
        elseif what == "key" then
            pinesy.type(rest)
            coroutine.yield()
            while pinesy.typing() do coroutine.yield() end
        elseif what == "hold" then
            local k, n = rest:match("(%S+) (%d+)")
            local f = field(k)
            f:set_value(1)
            frames(tonumber(n))
            f:clear_value()
            frames(3)
        elseif what == "for" then
            wait_for(function() return get("waits") == kinds[rest] end, l)
            frames(2)
        elseif what == "tap" then
            for k in rest:gmatch("%S+") do tap(k) end
        elseif what == "line" or what == "last" then
            wait_for(function() return get("waits") == 2 end, l)
            local n = tonumber(rest)
            if what == "last" then n = get("wait_lines") + 1 - n end
            for _ = 2, n do tap("a") end
            tap("space")
        elseif what == "put" then
            local r, c = rest:match("(%d+) (%d+)")
            local top, left = math.max(0, math.min(39, r - 5)), math.max(0, math.min(69, c - 5))
            wait_for(function() return get("waits") == 5 end, l)
            put("view_at", top) put("view_at+1", left)
            put("cursor", r - top) put("cursor+1", c - left)
            frames(2)
        elseif what == "sounds" then
            LISTEN = true
        elseif what == "watch" then
            watch = tonumber(rest)
        elseif what == "arm" then
            local t, n = rest:match("(%d+) (%d+)")
            local things = orig(0xB72A) + 256 * orig(0xB72B)
            wait_for(function() return get("waits") ~= 0 end, l)
            local k = 0
            for u = 0, 19 do
                local a = 0xD39F + 40 * u
                if orig(a + 37) & 0x81 == 0 then
                    while orig(things + 6 * k) ~= 0 do k = k + 1 end
                    set(things + 6 * k, tonumber(t)) set(things + 6 * k + 4, tonumber(n)) set(things + 6 * k + 5, 140 + u)
                    set(a + 23, k + 1) set(a + 35, tonumber(t)) set(a + 36, tonumber(n))
                    frames(2)
                end
            end
        elseif what == "armour" then
            wait_for(function() return get("waits") ~= 0 end, l)
            while get("waits") == 3 do
                tap("space")
                frames(4)
            end
        elseif what == "deploy" then
            local starts, spots = {}, {}
            wait_for(function() return get("waits") ~= 0 end, l)
            for i = 0, 5 do
                if orig(0xB65F + 3 * i) == orig(0xB712) then starts[orig(0xB65E + 3 * i)] = true end
            end
            local map = orig(0xD6BF, 4000)
            for i = 1, 4000 do
                if starts[map:byte(i)] then spots[#spots + 1] = i - 1 end
            end
            local n = 0
            while true do
                wait_for(function() return get("waits") ~= 0 end, l)
                if get("waits") ~= 5 then break end
                n = n + 1
                local s = spots[(n * 7) % #spots + 1]
                local r, c = s // 80, s % 80
                local top, left = math.max(0, math.min(39, r - 5)), math.max(0, math.min(69, c - 5))
                put("view_at", top) put("view_at+1", left) put("cursor", r - top) put("cursor+1", c - left)
                tap("space")
                frames(6)
            end
        elseif what == "auto" then
            local most, seen, shots = tonumber(rest), 0, 0
            while get("over") == 0 and orig(0xB711) < most do
                wait_for(function() return get("waits") ~= 0 end, l)
                local w = get("waits")
                if w == 2 then
                    local n = get("wait_lines")
                    n = n == 2 and 2 or n - 1
                    for _ = 2, n do tap("a") end
                    tap("space")
                elseif w == 7 then
                    shots = shots + 1
                    if shots < 4 then m.video:snapshot() end
                    tap("space")
                else
                    tap("space")
                end
                if orig(0xB711) ~= seen then
                    seen = orig(0xB711)
                    print(string.format("harness: %.1f turn %d points %d %d late %d", now(), seen, orig(0xB70F), orig(0xB710), get("late") + 256 * get("late+1")))
                end
                frames(3)
            end
            print(string.format("harness: expect auto: turn %d of %d points %d %d over %d MATCH", orig(0xB711), orig(0xB701), orig(0xB70F), orig(0xB710), get("over")))
        elseif what == "snap" then
            m.video:snapshot()
        elseif what == "until" or what == "not" then
            local v, n = rest:match("(%S+) (%d+)")
            local t = now() + 60
            while (get(v) == tonumber(n)) ~= (what == "until") do
                if now() > t then
                    print("harness: expect step " .. i .. " " .. l .. ": is " .. get(v) .. ": DIFFERENT")
                    m.video:snapshot()
                    m:exit()
                    return
                end
                coroutine.yield()
            end
        elseif what == "show" then
            local s = {}
            for v in rest:gmatch("%S+") do s[#s + 1] = v .. "=" .. get(v) end
            print("harness: expect " .. table.concat(s, " ") .. " MATCH")
        elseif what == "poke" then
            local v, n = rest:match("(%S+) (%d+)")
            put(v, tonumber(n))
        elseif what == "lua" then
            assert(load(rest))()
        end
    end
    m:exit()
end)
-- A sound: count, repeats, four pairs of step and length. sound.c changes its copy while it plays.
local was_idle, from, due = 1, 0, 0
local function sound_check()
    local idle = get("sound_c__idle")
    if idle == 0 and was_idle == 1 then
        local t, v = {}, 0
        for i = 0, 9 do t[i] = get("sound_c__now+" .. i) end
        local count, repeats, length, step = t[0], t[1], {}, {}
        for i = 0, 3 do step[i], length[i] = t[2 + i], t[6 + i] end
        for _ = 1, count do
            for i = 0, 3 do
                v = v + repeats * ((length[i] == 0 and 256 or length[i]) * 63 + 96)
                length[i] = (length[i] + step[i]) & 255
            end
        end
        from, due = now(), v / 3500000
    elseif idle == 1 and was_idle == 0 then
        local took = now() - from
        print(string.format("harness: expect sound of %.0f ms took %.0f ms %s", due * 1000, took * 1000, math.abs(took - due) < 0.05 and "MATCH" or "(cut short)"))
    end
    was_idle = idle
end
STEP = emu.add_machine_frame_notifier(function()
    if LISTEN then sound_check() end
    if watch > 0 and get("computer") == 1 and get("covered") == 0 and get("hidden") == 0 and now() - watched > 0.35 then
        watched = now()
        watch = watch - 1
        m.video:snapshot()
    end
    if coroutine.status(run) == "dead" then return end
    local ok, e = coroutine.resume(run)
    if not ok then
        print("harness: expect steps: " .. e .. ": DIFFERENT")
        m:exit()
    end
end)
