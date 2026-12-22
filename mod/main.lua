local DEFAULT_MAX_SPARES = 100
local MIN_MAX_SPARES = 8
local MAX_MAX_SPARES = 100
local max_spares = DEFAULT_MAX_SPARES

local function configure_spares()
    local cfg = DCT.config({ max_blade_spares = DEFAULT_MAX_SPARES })
    local value = cfg.max_blade_spares
    if type(value) ~= "number" or value ~= value or value == math.huge or value == -math.huge then
        value = DEFAULT_MAX_SPARES
    end
    max_spares = math.max(MIN_MAX_SPARES, math.min(MAX_MAX_SPARES, math.floor(value)))

    -- Replace any legacy fixed tweak (v1.0.0) and avoid duplicate entries on reload.
    DCT.untweak()
    DCT.tweak({ target = "settings:DCTBladeSettings", set = { MaxKeepSpares = max_spares } })
end

DCT.on("tweaks_applied", function()
    if not DCT.has_authority() then return end
    local settings = DCT.object("/Script/AITycoon.Default__DCTBladeSettings")
    if settings and settings.MaxKeepSpares == max_spares then
        DCT.log("Blade spare limit active (%d)", max_spares)
    else
        DCT.warn("Blade spare limit of %d was not applied yet", max_spares)
    end
end)

-- ModKit clears Lua tweaks when reloading data. Re-register with the current config.
DCT.on("data_reloaded", configure_spares)
configure_spares()

local library, load_error = DCT.dll("TechnicianShift.dll")
if not library then
    DCT.warn("Technician hook inactive: %s", tostring(load_error))
    return
end

DCT.on_native("DCTTechnicianShift.paused_work", function()
    DCT.log("Technician work ran during Time Stop")
end)

local status, call_error = library.call("start")
if status == "active" then
    DCT.log("Technician hook active")
else
    DCT.warn("Technician hook inactive: %s", tostring(status or call_error))
end
