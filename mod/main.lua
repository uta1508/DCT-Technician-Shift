DCT.on("tweaks_applied", function()
    if not DCT.has_authority() then return end
    local settings = DCT.object("/Script/AITycoon.Default__DCTBladeSettings")
    if settings and settings.MaxKeepSpares == 100 then
        DCT.log("Blade spare limit active (100)")
    else
        DCT.warn("Blade spare limit of 100 was not applied")
    end
end)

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
