#include "dctmk_hooks.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>

namespace {
using Byte = std::uint8_t;
using Tick = void (*)(Byte*, float);
using StaffRoutine = void (*)(Byte*);
using TechnicianTick = void (*)(Byte*, Byte*, float);
using GetStaffSettings = Byte* (*)();
using WorldTime = double (*)(Byte*);

constexpr char ModId[] = "DCTTechnicianShift";
constexpr std::size_t Owner = 0xA8;
constexpr std::size_t LocalRole = 0x168;
constexpr std::size_t Staff = 0x3D0;
constexpr std::size_t TimeStopped = 0x470;
constexpr std::size_t StoppedAt = 0x478;
constexpr std::size_t PausedTotal = 0x480;
constexpr std::size_t Employees = 0xE8;
constexpr std::size_t StaffClock = 0x1C0;
constexpr std::size_t EmployeeSize = 0xC8;
constexpr std::size_t EmployeeRole = 0x18;
constexpr std::size_t EmployeeState = 0x3C;
constexpr Byte Authority = 3;
constexpr Byte Technician = 5;
constexpr Byte Leaving = 8;

struct EmployeeArray {
    Byte* data;
    std::int32_t count;
    std::int32_t capacity;
};

dctmk_api api{};
Byte* image = nullptr;
Tick original_project_tick = nullptr;
StaffRoutine original_cleanup = nullptr;
StaffRoutine original_scan = nullptr;
TechnicianTick original_technician = nullptr;
GetStaffSettings get_staff_settings = nullptr;
StaffRoutine notify_staff = nullptr;
bool active = false;
bool reported = false;

struct PauseStep {
    Byte* staff = nullptr;
    double previous_time = 0;
    float accumulated = 0;
    float scan_remaining = 0;
} pause_step;

template <typename T>
T& field(Byte* object, std::size_t offset) {
    return *reinterpret_cast<T*>(object + offset);
}

bool is_staff(Byte* staff) {
    return staff && field<Byte*>(staff, 0) == image + 0x8D0CA98;
}

double world_time(Byte* state) {
    auto* vtable = field<Byte*>(state, 0);
    return field<WorldTime>(vtable, 0x740)(state);
}

// The native technician routines record absolute cooldowns against Staff.Clock.
// Include stopped time for those routines, then restore the shared staff clock.
class TechnicianClock {
public:
    explicit TechnicianClock(Byte* staff)
        : clock_(field<float>(staff, StaffClock)), saved_(clock_) {
        auto* state = field<Byte*>(staff, Owner);
        if (!state || field<Byte>(state, LocalRole) != Authority) return;
        double offset = field<double>(state, PausedTotal);
        if (field<Byte>(state, TimeStopped)) {
            offset += (std::max)(0.0, world_time(state) - field<double>(state, StoppedAt));
        }
        if (std::isfinite(offset) && offset > 0) clock_ += static_cast<float>(offset);
    }

    ~TechnicianClock() { clock_ = saved_; }
    TechnicianClock(const TechnicianClock&) = delete;
    TechnicianClock& operator=(const TechnicianClock&) = delete;

private:
    float& clock_;
    float saved_;
};

void cleanup(Byte* staff) {
    if (!active || !is_staff(staff)) return original_cleanup(staff);
    const TechnicianClock clock(staff);
    original_cleanup(staff);
}

void scan(Byte* staff) {
    if (!active || !is_staff(staff)) return original_scan(staff);
    const TechnicianClock clock(staff);
    original_scan(staff);
}

void tick_technician(Byte* staff, Byte* employee, float delta) {
    if (!active || !is_staff(staff)) return original_technician(staff, employee, delta);
    const TechnicianClock clock(staff);
    original_technician(staff, employee, delta);
}

bool is_technician(Byte* employee) {
    return field<Byte>(employee, EmployeeRole) == Technician &&
           field<Byte>(employee, EmployeeState) != Leaving;
}

void project_tick(Byte* project, float delta) {
    original_project_tick(project, delta);
    if (!active || !std::isfinite(delta) || delta <= 0) return;

    auto* state = field<Byte*>(project, Owner);
    if (!state || field<Byte>(state, LocalRole) != Authority ||
        field<Byte*>(state, 0x390) != project || !field<Byte>(state, TimeStopped)) {
        pause_step = {};
        return;
    }
    auto* staff = field<Byte*>(state, Staff);
    if (!is_staff(staff) || field<Byte*>(staff, Owner) != state) return;

    const auto employees = field<EmployeeArray>(staff, Employees);
    if (!employees.data || employees.count <= 0 || employees.count > employees.capacity) return;
    bool has_technician = false;
    for (std::int32_t i = 0; i < employees.count; ++i) {
        has_technician |= is_technician(employees.data + i * EmployeeSize);
    }
    if (!has_technician) {
        pause_step = {};
        return;
    }

    const double now = world_time(state);
    if (pause_step.staff != staff || now < pause_step.previous_time) {
        pause_step = {staff, now, 0, 0};
    }
    pause_step.previous_time = now;

    auto* settings = get_staff_settings();
    if (!settings || !field<Byte>(settings, 0x38)) return;
    const float interval = field<float>(settings, 0xB4); // StepSeconds
    if (!std::isfinite(interval) || interval <= 0) return;

    pause_step.accumulated += delta;
    if (pause_step.accumulated < interval) return;
    const float step = pause_step.accumulated;
    pause_step.accumulated = 0;

    cleanup(staff);
    pause_step.scan_remaining -= step;
    if (pause_step.scan_remaining <= 0) {
        scan(staff);
        pause_step.scan_remaining = (std::max)(0.5f, field<float>(settings, 0x20C)); // TechScanSeconds
    }
    for (std::int32_t i = 0; i < employees.count; ++i) {
        auto* employee = employees.data + i * EmployeeSize;
        if (is_technician(employee)) tick_technician(staff, employee, step);
    }
    notify_staff(staff);
    if (!reported) {
        reported = true;
        api.event("DCTTechnicianShift.paused_work", "active");
    }
}

bool matches(std::size_t rva, const char* bytes, std::size_t length) {
    return std::memcmp(image + rva, bytes, length) == 0;
}

template <std::size_t N>
bool matches(std::size_t rva, const char (&bytes)[N]) {
    return matches(rva, bytes, N - 1);
}

bool supported_build() {
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    const auto* headers = reinterpret_cast<const IMAGE_NT_HEADERS64*>(image + dos->e_lfanew);
    return headers->Signature == IMAGE_NT_SIGNATURE &&
           headers->FileHeader.TimeDateStamp == 0x67BE79BA &&
           headers->OptionalHeader.SizeOfImage == 0xAE4D000 &&
           matches(0x4DAA0C0, "\x40\x55\x53\x41\x55\x48\x8D\xAC\x24\xB0\xFE\xFF\xFF\x48\x81\xEC\x50\x02\x00\x00") &&
           matches(0x4DAAE66, "\x40\x84\xF6\x48\x8B\xB4\x24\x80\x02\x00\x00\x74\x46\x48\x8B\x8F\xC8\x03\x00\x00") &&
           matches(0x51399D0, "\x48\x89\x4C\x24\x08\x55\x53\x56\x57\x41\x54\x41\x55\x41\x56\x41\x57\x48\x8D\x6C\x24\xE1") &&
           matches(0x51565B0, "\x40\x55\x53\x56\x57\x41\x54\x41\x55\x41\x56\x41\x57\x48\x8D\xAC\x24\x38\xFE\xFF\xFF") &&
           matches(0x5165AA0, "\x40\x55\x53\x56\x57\x41\x56\x41\x57\x48\x8D\x6C\x24\xB8\x48\x81\xEC\x48\x01\x00\x00") &&
           matches(0x4D49DD0, "\x40\x53\x48\x83\xEC\x20\x33\xC9\xE8\xD3\xA9\xFA\xFF\x48\x8B\xD8") &&
           matches(0x5102D50, "\x40\x53\x48\x83\xEC\x20\x83\xB9\x38\x02\x00\x00\x00\x48\x8B\xD9");
}

struct Hook {
    const char* name;
    std::size_t address;
    void* detour;
    void** original;
};
} // namespace

extern "C" __declspec(dllexport) const char* start(const char*) {
    if (active) return "active";
    image = reinterpret_cast<Byte*>(GetModuleHandleW(L"AITycoon-Win64-Shipping.exe"));
    if (!image || !supported_build()) return "unsupported game build";
    if (!dctmk_hooks_load(&api)) return "ModKit native hook API unavailable";

    get_staff_settings = reinterpret_cast<GetStaffSettings>(image + 0x4D49DD0);
    notify_staff = reinterpret_cast<StaffRoutine>(image + 0x5102D50);
    const Hook hooks[] = {
        {"TechCleanup", 0x51399D0, reinterpret_cast<void*>(cleanup), reinterpret_cast<void**>(&original_cleanup)},
        {"TechScan", 0x51565B0, reinterpret_cast<void*>(scan), reinterpret_cast<void**>(&original_scan)},
        {"TechTick", 0x5165AA0, reinterpret_cast<void*>(tick_technician), reinterpret_cast<void**>(&original_technician)},
        {"ProjectTick", 0x4DAA0C0, reinterpret_cast<void*>(project_tick), reinterpret_cast<void**>(&original_project_tick)},
    };
    for (std::size_t i = 0; i < std::size(hooks); ++i) {
        const auto& hook = hooks[i];
        if (api.hook_inline(ModId, hook.name, image + hook.address, hook.detour, hook.original)) continue;
        while (i > 0) api.hook_remove(ModId, hooks[--i].name);
        return hook.name;
    }
    active = true;
    return "active";
}
