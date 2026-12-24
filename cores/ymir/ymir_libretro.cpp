// SwanStationPS5 Saturn edition - Ymir (the Sega Saturn emulator, GPL-3.0) as a libretro core.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// tools/build-ymir.sh links this file with ymir-core into one relocatable object and renames its retro_* functions
// ymir_retro_*, the way tools/build-swanstation.sh packs SwanStation; src/core/host.c drives it through that table.
// The way the core is driven (BIOS, disc, cartridge, controllers, frames, sound, save states) follows YmirPS5's
// apps/ymir-ps5/src/main.cpp and storage.cpp.
//
//   video   Ymir's software renderer; its RGB888 frames (red in the low byte) go out as XRGB8888.
//   audio   the SCSP's 44.1 kHz stereo samples, batched once per frame.
//   input   two Saturn controllers from the RetroPad, laid out as YmirPS5 lays out the DualSense:
//           Cross A, Circle B, R1 C, Square X, Triangle Y, L1 Z, L2 L, R2 R, OPTIONS Start. Each port takes what
//           retro_set_controller_port_device asks for: the Control Pad (RETRO_DEVICE_JOYPAD), the 3D Control Pad
//           (RETRO_DEVICE_ANALOG: the left stick, L2 and R2 as its analog triggers), the Arcade Racer wheel (analog
//           subclass 1: the left stick steers) or the Virtua Gun (RETRO_DEVICE_LIGHTGUN, in either port: aimed where the
//           frontend aims, R2 fires, Start; off the screen it reloads), with a crosshair drawn where it aims
//           (ymir_crosshair).
//   discs   a .m3u playlist's discs, swapped through the disk control interface (the tray opens, the disc changes,
//           the tray closes).
//   saves   the Saturn's internal backup memory: each game's own, <save dir>/backup/<product number>.bup (a playlist's
//           first disc's, so every disc of a game shares it; empty the first time the game starts),
//           or with the ymir_backup_memory option "shared" (and for the BIOS alone) <save dir>/ymir_internal.bup, one
//           for every game as on the console. A game's backup memory cartridge, when it needs one, likewise
//           (<product number>-cartridge.bup). retro_bup_* (renamed ymir_retro_bup_*, cores/ymir/ymir_bup.h): a backup
//           memory image's saves listed, deleted, exported and imported, for the frontend's Saves screen.
//   BIOS    from the system directory: the libretro names first, then any 512 KiB .bin file.
//   saves   the Saturn's internal backup memory lives in <save dir>/ymir_internal.bup, shared by every game as on the
//           console; Ymir writes it back itself (the frontend's memory-card code sees no SAVE_RAM).
//   options the Saturn's settings, as ymir_* variables (kOptions; src/core/host.c sets them from YmirStation's Settings):
//           region, CD read speed, cartridge and SH-2 cache when a game loads; deinterlacing, transparent meshes, sound
//           interpolation and CD speed also while it runs.
//   system  the SMPC's battery-backed settings (language, clock, sound mode) in <save dir>/ymir_saturn.cfg, in YmirPS5's
//           saturn.cfg format: loaded before the Saturn powers on, written whenever the BIOS changes them. The first
//           time, a YmirPS5 saturn.cfg beside the BIOS folder is taken over.

#include <libretro.h>

#include "ymir_bup.h"

#include <ymir/core/hash.hpp>
#include <ymir/db/game_db.hpp>
#include <ymir/db/rom_cart_db.hpp>
#include <ymir/hw/cart/rom_cart_defs.hpp>
#include <ymir/hw/cart/cart_impl_bup.hpp>
#include <ymir/hw/cart/cart_impl_dram.hpp>
#include <ymir/hw/cart/cart_impl_rom.hpp>
#include <ymir/sys/backup_ram.hpp>
#include <ymir/media/loader/loader.hpp>
#include <ymir/sys/clocks.hpp>
#include <ymir/sys/saturn.hpp>

#if !defined(YMIR_LIBRETRO_NO_STATES)
#include <cereal/archives/portable_binary.hpp>
#include <serdes/cereal_savestate.hpp>
#include <sstream>
#endif

#include <algorithm>
#include <array>
#include <cstdarg>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

retro_environment_t environ_cb;
retro_video_refresh_t video_cb;
retro_audio_sample_t audio_cb;
retro_audio_sample_batch_t audio_batch_cb;
retro_input_poll_t input_poll_cb;
retro_input_state_t input_state_cb;
retro_log_printf_t log_cb;

std::unique_ptr<ymir::Saturn> saturn;
bool game_loaded = false;

// Frames: the renderer hands one over (possibly from its own thread); retro_run passes it on.
std::mutex frame_mutex;
std::vector<uint32_t> frame_pixels;
unsigned frame_width = 0, frame_height = 0;
bool frame_new = false;
std::vector<uint32_t> frame_out; // what video_cb was last given (the host keeps reading it until the next frame)

// Sound: interleaved stereo, gathered during RunFrame.
std::vector<int16_t> audio_samples;

// Controllers: what each port holds (as the frontend asked), and its report for this frame, read before it runs.
enum class PortDevice { ControlPad, AnalogPad, ArcadeRacer, VirtuaGun, None };
PortDevice port_device[2] = {PortDevice::ControlPad, PortDevice::ControlPad};
ymir::peripheral::PeripheralReport port_report[2];

// Discs: the game's (a playlist's several), the one in the drive, and whether the tray is open. A disc chosen while
// the tray is open goes in when it closes.
std::vector<fs::path> disc_images;
unsigned disc_index = 0;
bool tray_open = false, disc_chosen = false;
unsigned initial_index = 0; // the frontend's choice of the disc to start on (set_initial_image), for initial_path
std::string initial_path;

// The SMPC's battery-backed settings: where they are kept. The saves folder and the BIOS folder, for the cartridges.
fs::path smpc_path;
fs::path save_dir, bios_dir;
std::string game_key; // the game's product number as a file name, for its own backup memory; empty: the shared one

constexpr double kSampleRate = 44100.0;
constexpr size_t kStateHeader = 8; // "YMRS" + the length of the cereal data
constexpr size_t kStateMargin = 1024 * 1024; // room for a state to grow (cartridge RAM, a changing disc)

void Log(enum retro_log_level level, const char *fmt, ...) {
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (log_cb) {
        log_cb(level, "[Ymir] %s\n", line);
    } else {
        std::fprintf(stderr, "[Ymir] %s\n", line);
    }
}

fs::path EnvironmentDirectory(unsigned id) {
    const char *dir = nullptr;
    if (environ_cb && environ_cb(id, &dir) && dir && *dir) {
        return fs::path(dir);
    }
    return {};
}

std::string Option(const char *key); // below, with the options

// The Saturn BIOSes known by their CRC-32: MAME's lists (src/mame/sega/sat_console.cpp: saturnjp, saturn/saturneu,
// vsaturn, hisaturn). japan: the Japanese Saturn's (the overseas ones are for North America, Europe and Asia).
// machine 0 a Sega Saturn, 1 another machine that plays its discs (JVC's V-Saturn, Hitachi's Hi-Saturn).
struct KnownBIOS {
    uint32_t crc;
    bool japan;
    int machine, version;
    const char *name;
};
constexpr KnownBIOS kKnownBIOS[] = {
    {0x224B752Cu, true, 0, 1010, "Saturn v1.01 (Japan)"},       {0xB3C63C25u, true, 0, 1003, "Saturn v1.003 (Japan)"},
    {0x2ABA43C2u, true, 0, 1000, "Saturn v1.00 (Japan)"},       {0x4AFCF0FAu, false, 0, 1010, "Saturn v1.01a (overseas)"},
    {0xF90F0089u, false, 0, 1000, "Saturn v1.00a (overseas)"},  {0xE4D61811u, true, 1, 1000, "V-Saturn (Japan)"},
    {0x3408DBF4u, true, 1, 1020, "Hi-Saturn v1.02 (Japan)"},    {0x721E1B60u, true, 1, 1010, "Hi-Saturn v1.01 (Japan)"},
};

uint32_t CRC32(const uint8_t *p, size_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

// Which known BIOS a 512 KiB file is, or -1 (-2: not 512 KiB)
int IdentifyBIOS(const fs::path &path) {
    std::error_code error;
    if (!fs::is_regular_file(path, error) || fs::file_size(path, error) != ymir::sys::kIPLSize) {
        return -2;
    }
    std::vector<uint8_t> data(ymir::sys::kIPLSize);
    std::ifstream file(path, std::ios::binary);
    if (!file.read(reinterpret_cast<char *>(data.data()), data.size())) {
        return -2;
    }
    const uint32_t crc = CRC32(data.data(), data.size());
    for (size_t i = 0; i < std::size(kKnownBIOS); ++i) {
        if (kKnownBIOS[i].crc == crc) {
            return (int)i;
        }
    }
    return -1;
}

// The BIOS for a game of one side (Japan, or overseas): the file Settings chose for that side if it's there (the
// ymir_bios_japan / ymir_bios_overseas options), else Automatic: a known BIOS of that side, a Saturn's before another
// machine's, the newest first; then a known one of the other side; then any other file of exactly 512 KiB, the usual
// names first (saturn_bios.bin, sega_101.bin, mpr-17933.bin, boot.bin, bios.bin), then by name.
fs::path FindBIOS(const fs::path &dir, bool japan) {
    if (dir.empty()) {
        return {};
    }
    const std::string chosen = Option(japan ? "ymir_bios_japan" : "ymir_bios_overseas");
    std::error_code error;
    // a file of a zip of the BIOS folder: "<zip>/<file>", unpacked by the app into the folder's .unzipped
    const fs::path chosen_path = chosen.find('/') != std::string::npos ? dir / ".unzipped" / chosen : dir / chosen;
    if (!chosen.empty() && chosen != "auto" && IdentifyBIOS(chosen_path) >= -1) {
        return chosen_path;
    }
    static constexpr const char *kNames[] = {"saturn_bios.bin", "sega_101.bin", "mpr-17933.bin", "boot.bin",
                                             "bios.bin"};
    struct Candidate {
        fs::path path;
        int known;
        int rank;
    };
    std::vector<Candidate> found;
    // the folder's files, then those its zips were unpacked to (.unzipped/<zip>/<file>)
    std::vector<fs::directory_entry> files;
    for (fs::directory_iterator it(dir, error), end; !error && it != end; it.increment(error)) {
        files.push_back(*it);
    }
    error.clear();
    for (fs::directory_iterator zip(dir / ".unzipped", error), end; !error && zip != end; zip.increment(error)) {
        std::error_code inner;
        for (fs::directory_iterator it(zip->path(), inner), end2; !inner && it != end2; it.increment(inner)) {
            files.push_back(*it);
        }
    }
    for (const fs::directory_entry &entry : files) {
        const fs::directory_entry *it = &entry;
        const int known = IdentifyBIOS(it->path());
        if (known < -1) {
            continue;
        }
        int rank;
        if (known >= 0) {
            const KnownBIOS &k = kKnownBIOS[known];
            rank = (k.japan == japan ? 0 : 20000) + k.machine * 10000 - k.version;
        } else {
            rank = 40000 + (int)std::size(kNames);
            for (size_t n = 0; n < std::size(kNames); ++n) {
                if (it->path().filename() == kNames[n]) {
                    rank = 40000 + (int)n;
                }
            }
        }
        found.push_back({it->path(), known, rank});
    }
    std::ranges::sort(found, [](const Candidate &a, const Candidate &b) {
        return a.rank != b.rank ? a.rank < b.rank : a.path.filename() < b.path.filename();
    });
    return found.empty() ? fs::path{} : found.front().path;
}

std::string DescribeBIOS(const fs::path &path) {
    const int known = IdentifyBIOS(path);
    return known >= 0 ? std::string(kKnownBIOS[known].name) : std::string("not a known dump");
}

bool LoadBIOS(const fs::path &path) {
    auto rom = std::make_unique<std::array<uint8, ymir::sys::kIPLSize>>();
    std::ifstream file(path, std::ios::binary);
    if (!file.read(reinterpret_cast<char *>(rom->data()), rom->size())) {
        return false;
    }
    saturn->LoadIPL(*rom);
    return true;
}

// The SMPC's settings in YmirPS5's saturn.cfg format: "YMIRPS5_SATURN_1", the four SMEM bytes, STE, the RTC offset and
// timestamp (YmirPS5 apps/ymir-ps5/src/storage.cpp, ReadSystemSettings and WriteSystemSettings).
bool ReadSystemSettings(const fs::path &path, ymir::smpc::PersistentSMPCData &settings) {
    std::ifstream in(path);
    std::string magic;
    std::array<unsigned, 4> memory{};
    unsigned initialized = 0;
    ymir::smpc::PersistentSMPCData saved{};
    if (!(in >> magic >> memory[0] >> memory[1] >> memory[2] >> memory[3] >> initialized >> saved.rtc.offset >>
          saved.rtc.timestamp) ||
        magic != "YMIRPS5_SATURN_1" || initialized > 1 ||
        std::ranges::any_of(memory, [](unsigned value) { return value > 255; })) {
        return false;
    }
    // Values outside the Saturn's four-digit years are a damaged file.
    constexpr int64_t maxSeconds = 10'000LL * 366 * 24 * 60 * 60;
    if (saved.rtc.offset < -maxSeconds || saved.rtc.offset > maxSeconds || saved.rtc.timestamp < -maxSeconds ||
        saved.rtc.timestamp > maxSeconds) {
        return false;
    }
    std::copy(memory.begin(), memory.end(), saved.SMEM.begin());
    saved.STE = initialized != 0;
    settings = saved;
    return true;
}

void WriteSystemSettings(const ymir::smpc::PersistentSMPCData &settings) {
    if (smpc_path.empty()) {
        return;
    }
    // Written beside it and renamed over it: a power cut mid-write leaves the old settings, not half of the new.
    const fs::path temp = smpc_path.string() + ".tmp";
    {
        std::ofstream out(temp, std::ios::trunc);
        out << "YMIRPS5_SATURN_1\n";
        for (const auto value : settings.SMEM) {
            out << unsigned(value) << ' ';
        }
        out << settings.STE << ' ' << settings.rtc.offset << ' ' << settings.rtc.timestamp << '\n';
        if (!out) {
            Log(RETRO_LOG_WARN, "could not write the Saturn's system settings to %s", temp.c_str());
            return;
        }
    }
    std::error_code error;
    fs::rename(temp, smpc_path, error);
    if (error) {
        Log(RETRO_LOG_WARN, "could not save the Saturn's system settings: %s", error.message().c_str());
    }
}

// Before the Saturn powers on: its settings from last time, else YmirPS5's (saturn.cfg beside the BIOS folder, when the
// BIOS is YmirPS5's), else a Saturn whose battery has run out (the BIOS asks for the language and clock). Only settings
// the BIOS has set count (STE): Ymir also reports the blank ones of a Saturn not set up yet, and those are saved too,
// so a blank file of ours must not hide YmirPS5's.
void LoadSystemSettings(const fs::path &saveDir, const fs::path &biosDir) {
    smpc_path = saveDir / "ymir_saturn.cfg";
    const fs::path ymirps5 = biosDir.parent_path() / "saturn.cfg";
    ymir::smpc::PersistentSMPCData settings{};
    if (ReadSystemSettings(smpc_path, settings) && settings.STE) {
        saturn->SMPC.LoadPersistentData(settings);
        Log(RETRO_LOG_INFO, "system settings from %s", smpc_path.c_str());
    } else if (ReadSystemSettings(ymirps5, settings) && settings.STE) {
        saturn->SMPC.LoadPersistentData(settings);
        WriteSystemSettings(settings);
        Log(RETRO_LOG_INFO, "system settings taken over from %s", ymirps5.c_str());
    } else {
        Log(RETRO_LOG_INFO, "no saved system settings: the BIOS will ask for them");
    }
    saturn->SMPC.SetPersistDataCallback({nullptr, [](const ymir::smpc::PersistentSMPCData &data, void *) {
                                             WriteSystemSettings(data);
                                         }});
}

// ------------------------------------------------------------------------------------------------- options

// The options and their values, the first one the default (libretro's "Description; a|b|c").
const struct retro_variable kOptions[] = {
    {"ymir_region", "Region; auto|north_america|japan|europe|asia"},
    {"ymir_cd_speed", "CD read speed; 2|4|8|16"},
    {"ymir_cartridge", "Cartridge; auto|none|dram8|dram32"},
    {"ymir_sh2_cache", "SH-2 cache emulation; off|on"},
    {"ymir_deinterlace", "Deinterlace; auto|off|on"},
    {"ymir_transparent_meshes", "Transparent meshes; off|on"},
    {"ymir_audio_interpolation", "Sound interpolation; linear|nearest"},
    {"ymir_backup_memory", "Backup memory; per_game|shared"},
    {"ymir_crosshair", "Virtua Gun crosshair; on|off"},
    {"ymir_bios_japan", "Saturn BIOS for Japanese games (a file of the BIOS folder); auto"},
    {"ymir_bios_overseas", "Saturn BIOS for other games (a file of the BIOS folder); auto"},
    {nullptr, nullptr},
};

std::string Option(const char *key) {
    struct retro_variable var = {key, nullptr};
    if (environ_cb && environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE, &var) && var.value) {
        return var.value;
    }
    for (const auto &option : kOptions) { // the default: the first value
        if (option.key && !std::strcmp(option.key, key)) {
            const char *values = std::strchr(option.value, ';') + 2;
            return std::string(values, std::strcspn(values, "|"));
        }
    }
    return {};
}

// What may change while a game runs.
bool crosshair = true; // the Virtua Gun's crosshair drawn where it aims
// Deinterlace's Auto: on while the game shows a high-resolution interlaced (double-density) picture, off otherwise
bool interlaced = false;

void ApplyLiveOptions() {
    using namespace ymir::core::config;
    crosshair = Option("ymir_crosshair") != "off";
    const int speed = std::atoi(Option("ymir_cd_speed").c_str());
    saturn->configuration.cdblock.readSpeedFactor = uint8(std::clamp(speed, 2, 200));
    saturn->configuration.audio.interpolation = Option("ymir_audio_interpolation") == "nearest"
                                                    ? audio::SampleInterpolationMode::NearestNeighbor
                                                    : audio::SampleInterpolationMode::Linear;
    saturn->VDP.ModifyEnhancements([](ymir::vdp::config::Enhancements &enhancements) {
        enhancements.deinterlace = Option("ymir_deinterlace") == "on" || (Option("ymir_deinterlace") == "auto" && interlaced);
        enhancements.transparentMeshes = Option("ymir_transparent_meshes") == "on";
    });
}

// What applies when a game (or the BIOS) starts: the region the Saturn says it is, and the SH-2s' caches.
// Auto: the disc's own region, North America first when it lists several, as YmirPS5. Forced: that one.
bool region_forced = false;
bool region_pal = false; // the region forced, or the first preferred one, is Europe's: 50 Hz
void ApplyStartOptions() {
    using R = ymir::core::config::sys::Region;
    const std::string region = Option("ymir_region");
    static constexpr std::pair<const char *, R> kRegions[] = {
        {"north_america", R::NorthAmerica}, {"japan", R::Japan}, {"europe", R::EuropePAL}, {"asia", R::AsiaNTSC}};
    std::vector<R> order{R::NorthAmerica, R::Japan, R::EuropePAL, R::AsiaNTSC};
    region_forced = false;
    for (const auto &[name, value] : kRegions) {
        if (region == name) {
            std::erase(order, value);
            order.insert(order.begin(), value);
            region_forced = true;
        }
    }
    region_pal = order.front() == R::EuropePAL;
    saturn->configuration.system.autodetectRegion = !region_forced;
    saturn->configuration.system.preferredRegionOrder = order;
    saturn->EnableSH2CacheEmulation(Option("ymir_sh2_cache") == "on");
    ApplyLiveOptions();
    Log(RETRO_LOG_INFO, "options: region %s, CD %sx, SH-2 cache %s, deinterlace %s, transparent meshes %s, sound %s",
        region.c_str(), Option("ymir_cd_speed").c_str(), Option("ymir_sh2_cache").c_str(),
        Option("ymir_deinterlace").c_str(), Option("ymir_transparent_meshes").c_str(),
        Option("ymir_audio_interpolation").c_str());
}

// The region chosen (or the first preferred, with no disc): Ymir's UsePreferredRegion sets the SMPC's area code but,
// unlike AutodetectRegion, leaves the video standard as it was, so a European Saturn is made 50 Hz here.
void UseChosenRegion() {
    using V = ymir::core::config::sys::VideoStandard;
    saturn->UsePreferredRegion();
    saturn->SetVideoStandard(region_pal ? V::PAL : V::NTSC);
}

// The internal backup memory: the game's own, or the shared one (see the top of the file).
fs::path BackupPath(const char *suffix) {
    if (game_key.empty()) {
        return save_dir / (std::string("ymir_") + (*suffix ? "cartridge" : "internal") + ".bup");
    }
    return save_dir / "backup" / (game_key + suffix + ".bup");
}

void LoadBackupMemory() {
    const fs::path path = BackupPath("");
    std::error_code error;
    if (!game_key.empty() && !fs::exists(path, error)) {
        // the game's first start with its own memory: an empty one (the Saves screen moves saves into it)
        fs::create_directories(path.parent_path(), error);
        Log(RETRO_LOG_INFO, "backup memory %s: first start, a new one", path.c_str());
        error.clear();
    }
    saturn->LoadInternalBackupMemoryImage(path, false, error);
    if (error) {
        Log(RETRO_LOG_WARN, "backup memory %s: %s", path.c_str(), error.message().c_str());
    } else {
        Log(RETRO_LOG_INFO, "backup memory %s", path.c_str());
    }
}

// The cartridge: the one the game needs from Ymir's database (YmirPS5's "Automatic" setting), or the one chosen.
// A ROM cartridge's dump (2 MiB): the file named as MAME names it, or any file whose contents are that cartridge's (Ymir's
// database knows each one's hash, as Ymir's own app finds them), in the BIOS folder: the one the Saturn BIOS came from,
// then YmirStation's and YmirPS5's. Empty when there is none.
std::vector<uint8> FindROMCartridge(const char *name, const ymir::db::ROMCartInfo &info, fs::path &found) {
    std::vector<fs::path> dirs{bios_dir};
    const fs::path data = bios_dir.parent_path().parent_path(); // /data, beside YmirStation's and YmirPS5's folders
    for (const char *dir : {"YmirStation/bios", "YmirPS5/bios"}) {
        std::error_code error;
        const fs::path path = data / dir;
        if (fs::is_directory(path, error) && !fs::equivalent(path, bios_dir, error)) {
            dirs.push_back(path);
        }
    }
    const auto read = [](const fs::path &path, std::vector<uint8> &rom) {
        std::error_code error;
        if (!fs::is_regular_file(path, error) || fs::file_size(path, error) != ymir::cart::kROMCartSize) {
            return false;
        }
        rom.resize(ymir::cart::kROMCartSize);
        std::ifstream file(path, std::ios::binary);
        return bool(file.read(reinterpret_cast<char *>(rom.data()), std::streamsize(rom.size())));
    };
    const auto known = [&](const std::vector<uint8> &rom) {
        return ymir::CalcHash128(rom.data(), rom.size(), ymir::cart::kROMCartHashSeed) == info.hash;
    };
    std::vector<uint8> rom;
    for (const auto &dir : dirs) { // by its name
        if (read(dir / name, rom)) {
            found = dir / name;
            if (!known(rom)) {
                Log(RETRO_LOG_WARN, "%s isn't the known dump of %s's cartridge: using it anyway", found.c_str(),
                    info.gameName);
            }
            return rom;
        }
    }
    for (const auto &dir : dirs) { // by its contents, under any name
        std::error_code error;
        for (fs::directory_iterator it(dir, error), end; !error && it != end; it.increment(error)) {
            if (read(it->path(), rom) && known(rom)) {
                found = it->path();
                return rom;
            }
        }
    }
    return {};
}

void InsertCartridgeForDisc() {
    using Cart = ymir::db::Cartridge;
    const auto &cd = saturn->GetCDInterface();
    const ymir::db::GameInfo *info = nullptr;
    if (cd.HasDisc() && cd.GetDiscHeader().IsValid()) {
        info = ymir::db::GetGameInfo(cd.GetDiscHeader().productNumber, saturn->GetDiscHash());
    }
    const std::string choice = Option("ymir_cartridge");
    Cart wanted = info ? info->GetCartridge() : Cart::None;
    if (choice == "none") {
        wanted = Cart::None;
    } else if (choice == "dram8") {
        wanted = Cart::DRAM8Mbit;
    } else if (choice == "dram32") {
        wanted = Cart::DRAM32Mbit;
    }
    switch (wanted) {
    case Cart::DRAM8Mbit:
        saturn->InsertCartridge<ymir::cart::DRAM8MbitCartridge>();
        Log(RETRO_LOG_INFO, "inserted the 1 MiB RAM cartridge (%s)", choice.c_str());
        break;
    case Cart::DRAM32Mbit:
        saturn->InsertCartridge<ymir::cart::DRAM32MbitCartridge>();
        Log(RETRO_LOG_INFO, "inserted the 4 MiB RAM cartridge (%s)", choice.c_str());
        break;
    case Cart::DRAM48Mbit:
        saturn->InsertCartridge<ymir::cart::DRAM48MbitCartridge>();
        Log(RETRO_LOG_INFO, "inserted the 6 MiB RAM cartridge (%s)", choice.c_str());
        break;
    case Cart::BackupRAM: {
        // a 4 Mbit backup memory cartridge (Sega's Power Memory), kept beside the internal memory
        const fs::path path = BackupPath("-cartridge");
        ymir::bup::BackupMemory memory;
        std::error_code error;
        fs::create_directories(path.parent_path(), error);
        memory.CreateFrom(path, false, error, ymir::bup::BackupMemorySize::_4Mbit);
        if (error) {
            Log(RETRO_LOG_WARN, "backup memory cartridge %s: %s", path.c_str(), error.message().c_str());
            saturn->RemoveCartridge();
            break;
        }
        saturn->InsertCartridge<ymir::cart::BackupMemoryCartridge>(std::move(memory));
        Log(RETRO_LOG_INFO, "inserted the backup memory cartridge (%s)", path.c_str());
        break;
    }
    case Cart::ROM_KOF95:
    case Cart::ROM_Ultraman: {
        // the game's own ROM cartridge, from its 2 MiB dump in the BIOS folder
        const bool kof = wanted == Cart::ROM_KOF95;
        const auto &info = kof ? ymir::db::kKOF95ROMInfo : ymir::db::kUltramanROMInfo;
        const char *name = kof ? "mpr-18811-mx.ic1" : "mpr-19367-mx.ic1";
        fs::path found;
        const std::vector<uint8> rom = FindROMCartridge(name, info, found);
        if (rom.empty()) {
            // the game says its cartridge isn't inserted properly (in Japanese): say what's missing, and where it goes
            char text[512];
            std::snprintf(text, sizeof(text), "ERROR: %s needs its ROM cartridge: put its dump (%s, 2 MB) in %s",
                          info.gameName, name, bios_dir.c_str());
            Log(RETRO_LOG_WARN, "%s", text + 7);
            if (environ_cb) {
                retro_message message{text, 600};
                environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE, &message);
            }
            saturn->RemoveCartridge();
            break;
        }
        saturn->InsertCartridge<ymir::cart::ROMCartridge>()->LoadROM(rom);
        Log(RETRO_LOG_INFO, "inserted the %s ROM cartridge (%s)", info.gameName, found.c_str());
        break;
    }
    default: saturn->RemoveCartridge(); break;
    }
}

ymir::peripheral::Button ReadButtons(unsigned port) {
    using B = ymir::peripheral::Button;
    static constexpr std::pair<unsigned, B> kMapping[] = {
        {RETRO_DEVICE_ID_JOYPAD_UP, B::Up},       {RETRO_DEVICE_ID_JOYPAD_DOWN, B::Down},
        {RETRO_DEVICE_ID_JOYPAD_LEFT, B::Left},   {RETRO_DEVICE_ID_JOYPAD_RIGHT, B::Right},
        {RETRO_DEVICE_ID_JOYPAD_B, B::A},         {RETRO_DEVICE_ID_JOYPAD_A, B::B},
        {RETRO_DEVICE_ID_JOYPAD_R, B::C},         {RETRO_DEVICE_ID_JOYPAD_Y, B::X},
        {RETRO_DEVICE_ID_JOYPAD_X, B::Y},         {RETRO_DEVICE_ID_JOYPAD_L, B::Z},
        {RETRO_DEVICE_ID_JOYPAD_L2, B::L},        {RETRO_DEVICE_ID_JOYPAD_R2, B::R},
        {RETRO_DEVICE_ID_JOYPAD_START, B::Start},
    };
    B report = B::Default;
    if (!input_state_cb) {
        return report;
    }
    for (const auto &[id, button] : kMapping) {
        if (input_state_cb(port, RETRO_DEVICE_JOYPAD, 0, id)) {
            report &= ~button;
        }
    }
    return report;
}

// A stick axis (-32768..32767) as the Saturn's 0x00..0xFF, its middle at `centre`.
uint8 Axis(int16_t value, int centre) {
    const int v = centre + (value * (value < 0 ? centre : 0xFF - centre)) / 32767;
    return uint8(std::clamp(v, 0, 0xFF));
}

// An analog trigger's travel (0..32767) as 0x00..0xFF.
uint8 Trigger(unsigned port, unsigned id) {
    const int v = input_state_cb ? input_state_cb(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_BUTTON, id) : 0;
    return uint8(std::clamp(v / 128, 0, 0xFF));
}

// What port `port`'s controller reports this frame (the frame's size, for the gun's aim).
void ReadPort(unsigned port, unsigned width, unsigned height) {
    using namespace ymir::peripheral;
    PeripheralReport &out = port_report[port];
    const auto stick = [&](unsigned id) {
        return input_state_cb ? input_state_cb(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, id) : 0;
    };
    switch (port_device[port]) {
    case PortDevice::None:
        out.type = PeripheralType::None;
        break;
    case PortDevice::ControlPad:
        out.type = PeripheralType::ControlPad;
        out.report.controlPad.buttons = ReadButtons(port);
        break;
    case PortDevice::AnalogPad: {
        out.type = PeripheralType::AnalogPad;
        auto &r = out.report.analogPad;
        r.buttons = ReadButtons(port);
        r.analog = true;
        r.x = Axis(stick(RETRO_DEVICE_ID_ANALOG_X), 0x80);
        r.y = Axis(stick(RETRO_DEVICE_ID_ANALOG_Y), 0x80);
        r.l = Trigger(port, RETRO_DEVICE_ID_JOYPAD_L2);
        r.r = Trigger(port, RETRO_DEVICE_ID_JOYPAD_R2);
        break;
    }
    case PortDevice::ArcadeRacer: {
        out.type = PeripheralType::ArcadeRacer;
        auto &r = out.report.arcadeRacer;
        r.buttons = ReadButtons(port);
        r.wheel = Axis(stick(RETRO_DEVICE_ID_ANALOG_X), 0x7F);
        break;
    }
    case PortDevice::VirtuaGun: {
        out.type = PeripheralType::VirtuaGun;
        auto &r = out.report.virtuaGun;
        const auto gun = [&](unsigned id) {
            return input_state_cb ? input_state_cb(port, RETRO_DEVICE_LIGHTGUN, 0, id) : 0;
        };
        r.start = gun(RETRO_DEVICE_ID_LIGHTGUN_START) != 0;
        const bool offscreen = gun(RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN) != 0 || width == 0 || height == 0;
        // a shot off the screen reloads, as the reload button does
        r.reload = gun(RETRO_DEVICE_ID_LIGHTGUN_RELOAD) != 0 ||
                   (offscreen && gun(RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) != 0);
        r.trigger = !r.reload && gun(RETRO_DEVICE_ID_LIGHTGUN_TRIGGER) != 0;
        if (offscreen || r.reload) {
            r.x = r.y = 0xFFFF;
        } else {
            // -0x7FFF..0x7FFF across the picture -> the Saturn's pixels in it (as Ymir's own app aims)
            const auto to = [](int16_t v, unsigned size) {
                const int p = int((v + 32768) * int64_t(size) / 65536);
                return uint16(std::clamp(p, 1, int(size) - 1));
            };
            r.x = to(gun(RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X), width);
            r.y = to(gun(RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y), height);
        }
        break;
    }
    }
}

// Plugs into each port what it should hold; the report is filled from port_report.
void ConnectPorts() {
    for (unsigned port = 0; port < 2; ++port) {
        auto &peripheral = port == 0 ? saturn->SMPC.GetPeripheralPort1() : saturn->SMPC.GetPeripheralPort2();
        peripheral.SetPeripheralReportCallback({&port_report[port], [](ymir::peripheral::PeripheralReport &report,
                                                                     void *ctx) {
            const auto &mine = *static_cast<const ymir::peripheral::PeripheralReport *>(ctx);
            if (mine.type == report.type) {
                report.report = mine.report;
            }
        }});
        // nothing pressed, sticks centred, the gun off the screen, until the first frame reads the controller
        using namespace ymir::peripheral;
        PeripheralReport &r = port_report[port];
        r = {};
        switch (port_device[port]) {
        case PortDevice::ControlPad:
            peripheral.ConnectControlPad();
            r.type = PeripheralType::ControlPad;
            r.report.controlPad.buttons = Button::Default;
            break;
        case PortDevice::AnalogPad:
            peripheral.ConnectAnalogPad();
            r.type = PeripheralType::AnalogPad;
            r.report.analogPad = {.buttons = Button::Default, .analog = true, .x = 0x80, .y = 0x80, .l = 0, .r = 0};
            break;
        case PortDevice::ArcadeRacer:
            peripheral.ConnectArcadeRacer();
            r.type = PeripheralType::ArcadeRacer;
            r.report.arcadeRacer = {.buttons = Button::Default, .wheel = 0x7F};
            break;
        case PortDevice::VirtuaGun:
            peripheral.ConnectVirtuaGun();
            r.type = PeripheralType::VirtuaGun;
            r.report.virtuaGun = {.start = false, .trigger = false, .reload = false, .x = 0xFFFF, .y = 0xFFFF};
            break;
        case PortDevice::None: // nothing plugged in (a game such as Virtual On waits for a second player's Start)
            peripheral.DisconnectPeripherals();
            r.type = PeripheralType::None;
            break;
        }
    }
}

// ------------------------------------------------------------------------------------------------- discs

// The discs a .m3u lists, one a line (relative to it, or absolute); '#' lines are comments.
std::vector<fs::path> ReadPlaylist(const fs::path &m3u) {
    std::vector<fs::path> discs;
    std::ifstream in(m3u);
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) {
            line.pop_back();
        }
        const auto start = line.find_first_not_of(" \t");
        if (start == std::string::npos || line[start] == '#') {
            continue;
        }
        fs::path disc(line.substr(start));
        discs.push_back(disc.is_absolute() ? disc : m3u.parent_path() / disc);
    }
    return discs;
}

bool IsPlaylist(const fs::path &path);

// A disc image's header (a playlist's first disc's); false when it can't be read.
bool DiscHeader(const fs::path &path, ymir::media::SaturnHeader &header) {
    fs::path image = path;
    if (IsPlaylist(image)) {
        const auto discs = ReadPlaylist(image);
        if (discs.empty()) {
            return false;
        }
        image = discs.front();
    }
    ymir::media::Disc disc;
    if (!ymir::media::LoadDisc(image, disc, false, [](auto, const std::string &) {}) || !disc.header.IsValid()) {
        return false;
    }
    header = disc.header;
    return true;
}

// A disc image's product number ("MK-81086"), trimmed; a playlist's first disc's. Empty when it can't be read.
std::string DiscCode(const fs::path &path) {
    ymir::media::SaturnHeader header;
    if (!DiscHeader(path, header)) {
        return {};
    }
    std::string code = header.productNumber;
    const auto first = code.find_first_not_of(' ');
    const auto last = code.find_last_not_of(' ');
    return first == std::string::npos ? std::string{} : code.substr(first, last - first + 1);
}

// The product number as a file name: letters, digits and '-' only ("MK-81086" stays as it is).
std::string FileKey(const std::string &code) {
    std::string key;
    for (const char c : code) {
        key += std::isalnum(static_cast<unsigned char>(c)) || c == '-' ? c : '_';
    }
    return key;
}

bool IsPlaylist(const fs::path &path) {
    std::string ext = path.extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return ext == ".m3u";
}

bool ReadDisc(const fs::path &path, ymir::media::Disc &disc) {
    return ymir::media::LoadDisc(path, disc, false, [](auto, const std::string &message) {
        Log(RETRO_LOG_INFO, "%s", message.c_str());
    });
}

bool RETRO_CALLCONV DiskSetEjectState(bool eject) {
    if (!saturn || eject == tray_open) {
        return saturn != nullptr;
    }
    if (eject) {
        saturn->OpenTray();
        tray_open = true;
        Log(RETRO_LOG_INFO, "tray opened");
        return true;
    }
    if (disc_chosen) {
        disc_chosen = false;
        if (disc_index < disc_images.size()) {
            ymir::media::Disc disc;
            if (!ReadDisc(disc_images[disc_index], disc)) {
                Log(RETRO_LOG_ERROR, "could not open disc %u: %s", disc_index + 1, disc_images[disc_index].c_str());
                return false;
            }
            saturn->LoadDisc(std::move(disc));
            Log(RETRO_LOG_INFO, "disc %u in: %s", disc_index + 1, disc_images[disc_index].filename().c_str());
        } else {
            saturn->EjectDisc();
            Log(RETRO_LOG_INFO, "no disc in the drive");
        }
    }
    saturn->CloseTray();
    tray_open = false;
    return true;
}

bool RETRO_CALLCONV DiskGetEjectState() {
    return tray_open;
}

unsigned RETRO_CALLCONV DiskGetImageIndex() {
    return disc_index;
}

bool RETRO_CALLCONV DiskSetImageIndex(unsigned index) {
    if (!tray_open || index > disc_images.size()) { // == size: no disc
        return false;
    }
    if (index != disc_index) {
        disc_index = index;
        disc_chosen = true;
    }
    return true;
}

unsigned RETRO_CALLCONV DiskGetNumImages() {
    return unsigned(disc_images.size());
}

bool RETRO_CALLCONV DiskReplaceImageIndex(unsigned index, const struct retro_game_info *info) {
    if (index >= disc_images.size()) {
        return false;
    }
    if (!info || !info->path) {
        disc_images.erase(disc_images.begin() + index);
        if (disc_index > index || disc_index >= disc_images.size()) {
            disc_index = disc_index > 0 ? disc_index - 1 : 0;
        }
        return true;
    }
    disc_images[index] = info->path;
    if (index == disc_index) {
        disc_chosen = true;
    }
    return true;
}

bool RETRO_CALLCONV DiskAddImageIndex() {
    disc_images.emplace_back();
    return true;
}

bool RETRO_CALLCONV DiskSetInitialImage(unsigned index, const char *path) {
    initial_index = index;
    initial_path = path ? path : "";
    return true;
}

bool RETRO_CALLCONV DiskGetImagePath(unsigned index, char *path, size_t len) {
    if (index >= disc_images.size() || !path || len == 0) {
        return false;
    }
    std::snprintf(path, len, "%s", disc_images[index].c_str());
    return true;
}

bool RETRO_CALLCONV DiskGetImageLabel(unsigned index, char *label, size_t len) {
    if (index >= disc_images.size() || !label || len == 0) {
        return false;
    }
    std::snprintf(label, len, "%s", disc_images[index].stem().c_str());
    return true;
}

struct retro_disk_control_ext_callback disk_control = {
    DiskSetEjectState,  DiskGetEjectState,     DiskGetImageIndex, DiskSetImageIndex,
    DiskGetNumImages,   DiskReplaceImageIndex, DiskAddImageIndex, DiskSetInitialImage,
    DiskGetImagePath,   DiskGetImageLabel,
};

double FrameRate() {
    const bool pal = saturn->GetVideoStandard() == ymir::core::config::sys::VideoStandard::PAL;
    return pal ? ymir::sys::kPALFrameRate : ymir::sys::kNTSCFrameRate;
}

// The Virtua Gun's crosshair, drawn into a copy of the picture where the gun aims (ReadPort's mapping): a ring and a
// cross, white over a dark edge so it shows on any picture. Sized from the picture's height and widened by its pixels'
// shape (704 wide is half-width pixels), so it looks the same in every Saturn resolution.
void DrawCrosshair(std::vector<uint32_t> &px, unsigned w, unsigned h, int16_t aim_x, int16_t aim_y) {
    if (w < 16 || h < 16 || px.size() < size_t(w) * h) {
        return;
    }
    const float cx = float((aim_x + 32768) * int64_t(w)) / 65536.0f;
    const float cy = float((aim_y + 32768) * int64_t(h)) / 65536.0f;
    const float r = std::max(5.0f, float(h) / 24.0f);      // the ring's radius, in lines
    const float sx = float(w) * 3.0f / (float(h) * 4.0f);   // a pixel's width against its height, on a 4:3 picture
    const float line = std::max(1.0f, r / 7.0f);            // the white's thickness
    const float edge = line + 1.0f;                         // the dark edge's
    const int x0 = std::max(0, int(cx - (r + edge) * sx) - 1), x1 = std::min(int(w) - 1, int(cx + (r + edge) * sx) + 1);
    const int y0 = std::max(0, int(cy - r - edge) - 1), y1 = std::min(int(h) - 1, int(cy + r + edge) + 1);
    for (int pass = 0; pass < 2; ++pass) { // the dark edge, then the white over it
        const float t = pass == 0 ? edge : line;
        const uint32_t colour = pass == 0 ? 0x101010u : 0xF4F4F4u;
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float dx = (float(x) + 0.5f - cx) / sx, dy = float(y) + 0.5f - cy;
                const float dist = std::sqrt(dx * dx + dy * dy);
                const bool ring = std::fabs(dist - r) <= t * 0.5f;
                // the cross: from a gap in the middle out past the ring
                const bool cross = dist >= r * 0.35f && dist <= r * 1.35f &&
                                   (std::fabs(dx) <= t * 0.5f || std::fabs(dy) <= t * 0.5f);
                const bool dot = dist <= t * 0.6f;
                if (ring || cross || dot) {
                    px[size_t(y) * w + x] = colour;
                }
            }
        }
    }
}

void Connect() {
    saturn->VDP.UseSoftwareRenderer();
    saturn->VDP.SetSoftwareRenderCallback({nullptr, [](uint32 *fb, uint32 width, uint32 height, void *) {
                                               const std::lock_guard lock{frame_mutex};
                                               frame_pixels.resize(size_t(width) * height);
                                               for (size_t i = 0; i < frame_pixels.size(); ++i) {
                                                   const uint32 c = fb[i]; // 0xAABBGGRR
                                                   frame_pixels[i] = ((c & 0xFF) << 16) | (c & 0xFF00) |
                                                                     ((c >> 16) & 0xFF);
                                               }
                                               frame_width = width;
                                               frame_height = height;
                                               frame_new = true;
                                           }});
    saturn->SCSP.SetSampleCallback({nullptr, [](sint16 left, sint16 right, void *) {
                                        audio_samples.push_back(left);
                                        audio_samples.push_back(right);
                                    }});
    ConnectPorts();
}

} // namespace

// ------------------------------------------------------------------------------------------------- libretro API

extern "C" {

RETRO_API unsigned retro_api_version(void) {
    return RETRO_API_VERSION;
}

RETRO_API void retro_get_system_info(struct retro_system_info *info) {
    std::memset(info, 0, sizeof(*info));
    info->library_name = "Ymir";
#if defined(Ymir_VERSION)
    info->library_version = Ymir_VERSION;
#else
    info->library_version = "unknown";
#endif
    info->valid_extensions = "chd|cue|ccd|mds|iso";
    info->need_fullpath = true;
    info->block_extract = false;
}

RETRO_API void retro_get_system_av_info(struct retro_system_av_info *info) {
    std::memset(info, 0, sizeof(*info));
    info->geometry.base_width = 320;
    info->geometry.base_height = 224;
    info->geometry.max_width = 704;
    info->geometry.max_height = 512;
    info->geometry.aspect_ratio = 4.0f / 3.0f;
    info->timing.fps = saturn ? FrameRate() : ymir::sys::kNTSCFrameRate;
    info->timing.sample_rate = kSampleRate;
}

RETRO_API void retro_set_environment(retro_environment_t cb) {
    environ_cb = cb;
    bool yes = true;
    cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &yes); // the BIOS on its own: the Saturn's CD player and settings
    struct retro_log_callback logging;
    log_cb = cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging) ? logging.log : nullptr;
    cb(RETRO_ENVIRONMENT_SET_VARIABLES, const_cast<struct retro_variable *>(kOptions));
    // multi-disc games: a .m3u's discs, swapped from the frontend's menu
    unsigned disk_version = 0;
    if (cb(RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION, &disk_version) && disk_version >= 1) {
        cb(RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE, &disk_control);
    }
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t cb) {
    video_cb = cb;
}
RETRO_API void retro_set_audio_sample(retro_audio_sample_t cb) {
    audio_cb = cb;
}
RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) {
    audio_batch_cb = cb;
}
RETRO_API void retro_set_input_poll(retro_input_poll_t cb) {
    input_poll_cb = cb;
}
RETRO_API void retro_set_input_state(retro_input_state_t cb) {
    input_state_cb = cb;
}

RETRO_API void retro_init(void) {
    saturn = std::make_unique<ymir::Saturn>();
    Connect();
}

RETRO_API void retro_deinit(void) {
    saturn.reset();
    game_loaded = false;
}

RETRO_API void retro_set_controller_port_device(unsigned port, unsigned device) {
    if (port >= 2) {
        return;
    }
    PortDevice wanted = PortDevice::ControlPad;
    if (device == RETRO_DEVICE_NONE) {
        wanted = PortDevice::None;
    } else if (device == RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_ANALOG, 1)) {
        wanted = PortDevice::ArcadeRacer;
    } else if ((device & RETRO_DEVICE_MASK) == RETRO_DEVICE_ANALOG) {
        wanted = PortDevice::AnalogPad;
    } else if ((device & RETRO_DEVICE_MASK) == RETRO_DEVICE_LIGHTGUN) {
        wanted = PortDevice::VirtuaGun;
    }
    if (wanted == port_device[port]) {
        return;
    }
    port_device[port] = wanted;
    static const char *const kNames[] = {"Control Pad", "3D Control Pad", "Arcade Racer", "Virtua Gun", "nothing"};
    Log(RETRO_LOG_INFO, "port %u: %s", port + 1, kNames[int(wanted)]);
    if (saturn) {
        ConnectPorts();
    }
}

RETRO_API void retro_reset(void) {
    if (saturn) {
        saturn->Reset(true);
    }
}

RETRO_API bool retro_load_game(const struct retro_game_info *game) {
    if (!saturn) {
        return false;
    }
    enum retro_pixel_format format = RETRO_PIXEL_FORMAT_XRGB8888;
    if (!environ_cb || !environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
        Log(RETRO_LOG_ERROR, "the frontend can't show XRGB8888 frames");
        return false;
    }

    const fs::path systemDir = EnvironmentDirectory(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY);
    // a first BIOS to start from (the overseas one); once the disc is in and the region chosen, the one for its side
    fs::path bios = FindBIOS(systemDir, false);
    if (bios.empty() || !LoadBIOS(bios)) {
        Log(RETRO_LOG_ERROR, "no Saturn BIOS (a 512 KiB file such as saturn_bios.bin) in %s", systemDir.c_str());
        return false;
    }

    fs::path saveDir = EnvironmentDirectory(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY);
    if (saveDir.empty()) {
        saveDir = systemDir;
    }
    // the BIOS folder itself (not the BIOS file's folder: one from a zip is in its .unzipped), without a trailing '/'
    const fs::path biosFolder = systemDir.has_filename() ? systemDir : systemDir.parent_path();
    LoadSystemSettings(saveDir, biosFolder);
    save_dir = saveDir;
    bios_dir = biosFolder;
    ApplyStartOptions();

    disc_images.clear();
    disc_index = 0;
    tray_open = disc_chosen = false;
    if (game && game->path && *game->path) {
        // a playlist's discs, starting on the one the frontend asks for (the disc the game was left on)
        const fs::path path(game->path);
        if (IsPlaylist(path)) {
            disc_images = ReadPlaylist(path);
            if (disc_images.empty()) {
                Log(RETRO_LOG_ERROR, "the playlist %s lists no discs", game->path);
                return false;
            }
            if (initial_path == game->path && initial_index < disc_images.size()) {
                disc_index = initial_index;
            }
            Log(RETRO_LOG_INFO, "playlist: %zu discs, starting on disc %u", disc_images.size(), disc_index + 1);
        } else {
            disc_images.push_back(path);
        }
        initial_path.clear();
        ymir::media::Disc disc;
        if (!ReadDisc(disc_images[disc_index], disc)) {
            Log(RETRO_LOG_ERROR, "could not open the disc image %s", disc_images[disc_index].c_str());
            return false;
        }
        saturn->LoadDisc(std::move(disc));
        if (region_forced) {
            UseChosenRegion();
        } else {
            saturn->AutodetectRegion();
        }
        const auto &header = saturn->GetCDInterface().GetDiscHeader();
        Log(RETRO_LOG_INFO, "disc %s \"%s\"", header.productNumber.c_str(), header.gameTitle.c_str());
    } else {
        saturn->EjectDisc();
        UseChosenRegion();
        Log(RETRO_LOG_INFO, "no disc: starting the Saturn BIOS");
    }
    {
        const bool japan = saturn->SMPC.GetAreaCode() == 0x1; // the region the Saturn says it is (area code J)
        const fs::path side = FindBIOS(systemDir, japan);
        if (!side.empty() && side != bios && LoadBIOS(side)) {
            bios = side;
        }
        Log(RETRO_LOG_INFO, "BIOS %s: %s, for %s", bios.filename().c_str(), DescribeBIOS(bios).c_str(),
            japan ? "a Japanese Saturn" : "an overseas Saturn");
    }
    game_key.clear();
    if (game && game->path && *game->path && Option("ymir_backup_memory") != "shared") {
        game_key = FileKey(DiscCode(game->path)); // a playlist's first disc's: every disc of the game shares it
    }
    LoadBackupMemory();
    InsertCartridgeForDisc();
    saturn->Reset(true);

    {
        const std::lock_guard lock{frame_mutex};
        frame_new = false;
        frame_width = frame_height = 0;
    }
    audio_samples.clear();
    audio_samples.reserve(4096);
    game_loaded = true;
    return true;
}

RETRO_API bool retro_load_game_special(unsigned, const struct retro_game_info *, size_t) {
    return false;
}

RETRO_API void retro_unload_game(void) {
    if (saturn) {
        saturn->EjectDisc();
        saturn->RemoveCartridge();
    }
    disc_images.clear();
    disc_index = 0;
    tray_open = disc_chosen = false;
    game_loaded = false;
    interlaced = false;
}

RETRO_API unsigned retro_get_region(void) {
    return saturn && saturn->GetVideoStandard() == ymir::core::config::sys::VideoStandard::PAL ? RETRO_REGION_PAL
                                                                                                 : RETRO_REGION_NTSC;
}

RETRO_API void retro_run(void) {
    if (!game_loaded) {
        return;
    }
    if (input_poll_cb) {
        input_poll_cb();
    }
    bool changed = false;
    if (environ_cb && environ_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE, &changed) && changed) {
        ApplyLiveOptions();
    }
    {
        unsigned w, h;
        {
            const std::lock_guard lock{frame_mutex};
            w = frame_width;
            h = frame_height;
        }
        ReadPort(0, w, h);
        ReadPort(1, w, h);
    }

    audio_samples.clear();
    saturn->RunFrame();
    // Auto deinterlacing follows the picture's mode (single- or double-density interlace), changed at the end of a
    // frame and only when that mode does; every change is logged, whatever the setting, to see what a game does
    {
        const auto mode = saturn->VDP.GetProbe().GetInterlaceMode();
        const bool now = mode == ymir::vdp::InterlaceMode::DoubleDensity || mode == ymir::vdp::InterlaceMode::SingleDensity;
        if (now != interlaced) {
            interlaced = now;
            const std::string setting = Option("ymir_deinterlace");
            if (setting == "auto") {
                saturn->VDP.ModifyEnhancements(
                    [](ymir::vdp::config::Enhancements &enhancements) { enhancements.deinterlace = interlaced; });
            }
            Log(RETRO_LOG_INFO, "picture: %s (%ux%u); deinterlace %s%s",
                mode == ymir::vdp::InterlaceMode::DoubleDensity   ? "double-density interlaced"
                : mode == ymir::vdp::InterlaceMode::SingleDensity ? "single-density interlaced"
                                                                  : "progressive",
                frame_width, frame_height, setting.c_str(),
                setting == "auto" ? (interlaced ? ": on" : ": off") : "");
        }
    }

    // The renderer may run on its own thread: take the frame and its size together.
    static unsigned out_width = 0, out_height = 0;
    bool fresh = false;
    {
        const std::lock_guard lock{frame_mutex};
        if (frame_new) {
            frame_out.swap(frame_pixels);
            out_width = frame_width;
            out_height = frame_height;
            frame_new = false;
            fresh = true;
        }
    }
    if (video_cb) {
        // The Virtua Gun aimed at the picture: the crosshair over a copy, every frame (the aim moves between pictures)
        static std::vector<uint32_t> aimed;
        bool gun_shown = false;
        if (crosshair && port_device[0] == PortDevice::VirtuaGun && input_state_cb && out_width && out_height &&
            !frame_out.empty()) {
            const auto gun = [](unsigned id) { return input_state_cb(0, RETRO_DEVICE_LIGHTGUN, 0, id); };
            if (!gun(RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN)) {
                aimed = frame_out;
                DrawCrosshair(aimed, out_width, out_height, gun(RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X),
                              gun(RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y));
                gun_shown = true;
            }
        }
        // NULL: the same picture again (the Saturn hasn't finished a new one).
        const void *picture = gun_shown ? aimed.data() : fresh ? frame_out.data() : nullptr;
        video_cb(picture, out_width, out_height, out_width * sizeof(uint32_t));
    }

    if (audio_batch_cb) {
        size_t frames = audio_samples.size() / 2;
        const int16_t *data = audio_samples.data();
        while (frames > 0) {
            const size_t taken = audio_batch_cb(data, frames);
            if (taken == 0) {
                break;
            }
            frames -= std::min(taken, frames);
            data += taken * 2;
        }
    }
}

// Save states: Ymir's own SaveState, written with cereal as YmirPS5 does, behind a small header.
RETRO_API size_t retro_serialize_size(void) {
#if defined(YMIR_LIBRETRO_NO_STATES)
    return 0;
#else
    if (!game_loaded) {
        return 0;
    }
    auto state = std::make_unique<ymir::savestate::SaveState>();
    saturn->SaveState(*state);
    std::ostringstream out(std::ios::binary);
    {
        cereal::PortableBinaryOutputArchive archive{out};
        archive(*state);
    }
    return kStateHeader + out.str().size() + kStateMargin;
#endif
}

RETRO_API bool retro_serialize(void *data, size_t size) {
#if defined(YMIR_LIBRETRO_NO_STATES)
    (void)data, (void)size;
    return false;
#else
    if (!game_loaded) {
        return false;
    }
    try {
        auto state = std::make_unique<ymir::savestate::SaveState>();
        saturn->SaveState(*state);
        std::ostringstream out(std::ios::binary);
        {
            cereal::PortableBinaryOutputArchive archive{out};
            archive(*state);
        }
        const std::string bytes = out.str();
        if (kStateHeader + bytes.size() > size || bytes.size() > UINT32_MAX) {
            Log(RETRO_LOG_ERROR, "save state needs %zu bytes, the frontend gave %zu", kStateHeader + bytes.size(),
                size);
            return false;
        }
        auto *p = static_cast<uint8_t *>(data);
        std::memcpy(p, "YMRS", 4);
        const uint32_t length = uint32_t(bytes.size());
        std::memcpy(p + 4, &length, 4);
        std::memcpy(p + kStateHeader, bytes.data(), bytes.size());
        std::memset(p + kStateHeader + bytes.size(), 0, size - kStateHeader - bytes.size());
        return true;
    } catch (const std::exception &e) {
        Log(RETRO_LOG_ERROR, "save state: %s", e.what());
        return false;
    }
#endif
}

RETRO_API bool retro_unserialize(const void *data, size_t size) {
#if defined(YMIR_LIBRETRO_NO_STATES)
    (void)data, (void)size;
    return false;
#else
    if (!game_loaded || size < kStateHeader) {
        return false;
    }
    const auto *p = static_cast<const uint8_t *>(data);
    uint32_t length = 0;
    std::memcpy(&length, p + 4, 4);
    if (std::memcmp(p, "YMRS", 4) != 0 || kStateHeader + size_t(length) > size) {
        Log(RETRO_LOG_ERROR, "not a Ymir save state");
        return false;
    }
    try {
        std::istringstream in(std::string(reinterpret_cast<const char *>(p + kStateHeader), length),
                              std::ios::binary);
        auto state = std::make_unique<ymir::savestate::SaveState>();
        {
            cereal::PortableBinaryInputArchive archive{in};
            archive(*state);
        }
        if (!saturn->LoadState(*state)) {
            Log(RETRO_LOG_ERROR, "the save state doesn't fit this disc or BIOS");
            return false;
        }
        // As YmirPS5: an older state of a Saturn without a cartridge.
        if (state->scu.cartType == ymir::savestate::SCUSaveState::CartType::None &&
            saturn->GetCartridge().GetType() != ymir::cart::CartType::None) {
            saturn->RemoveCartridge();
        }
        audio_samples.clear();
        return true;
    } catch (const std::exception &e) {
        Log(RETRO_LOG_ERROR, "loading a save state: %s", e.what());
        return false;
    }
#endif
}

// SwanStationPS5's own addition to its core, which its library calls for discs it can't read itself (a .chd): the
// game's code from the disc. For a Saturn disc, the product number in its header ("MK-81086", "T-8104G").
RETRO_API bool retro_ds(const char *path, char *out, size_t size) {
    if (!path || !*path || !out || size == 0) {
        return false;
    }
    try {
        const std::string code = DiscCode(path); // a multi-disc game: its first disc's
        if (code.empty() || code.size() >= size) {
            return false;
        }
        std::memcpy(out, code.c_str(), code.size() + 1);
        return true;
    } catch (const std::exception &) {
        return false;
    }
}

// YmirStation's: the controllers a disc says it works with, the codes of its header ("JAG": J the Control Pad, A an
// analog controller, E the 3D Control Pad, G the Virtua Gun, S the Arcade Racer...), for Automatic in Settings >
// Controls. A multi-disc game: its first disc's.
RETRO_API bool retro_dp(const char *path, char *out, size_t size) {
    if (!path || !*path || !out || size == 0) {
        return false;
    }
    try {
        ymir::media::SaturnHeader header;
        if (!DiscHeader(path, header)) {
            return false;
        }
        std::string codes;
        for (const char c : header.rawCompatPeripherals) {
            if (c >= 'A' && c <= 'Z' && codes.size() + 1 < size) {
                codes += c;
            }
        }
        std::memcpy(out, codes.c_str(), codes.size() + 1);
        return true;
    } catch (const std::exception &) {
        return false;
    }
}

} // extern "C"

// ------------------------------------------------------------------------------------------------- backup memory
// The Saves screen's (cores/ymir/ymir_bup.h): Ymir's own handling of a backup memory image, on its file.

namespace {

// The image at `path`: mapped as it is (`write` false: changes stay in memory), or created and formatted when missing.
bool OpenBackup(const char *path, bool write, ymir::bup::BackupMemory &memory) {
    if (!path || !*path) {
        return false;
    }
    std::error_code error;
    if (fs::exists(path, error)) {
        return memory.LoadFrom(path, !write, error) == ymir::bup::BackupMemoryImageLoadResult::Success;
    }
    if (!write) {
        memory.CreateInMemory(ymir::bup::BackupMemorySize::_256Kbit); // none yet: an empty internal memory
        return true;
    }
    memory.CreateFrom(path, false, error, ymir::bup::BackupMemorySize::_256Kbit);
    return !error;
}

void PutBE32(std::ostream &out, uint32_t v) {
    const char b[4] = {char(v >> 24), char(v >> 16), char(v >> 8), char(v)};
    out.write(b, 4);
}

uint32_t GetBE32(const uint8_t *p) {
    return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}

uint32_t GetLE32(const uint8_t *p) {
    return uint32_t(p[3]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0];
}

// A fixed-size text field, up to its first NUL.
std::string Field(const uint8_t *p, size_t n) {
    size_t len = 0;
    while (len < n && p[len]) {
        ++len;
    }
    return std::string(reinterpret_cast<const char *>(p), len);
}

// A save's name as Ymir keeps it. Ymir reads a name back as all of its 11 bytes, a shorter one padded with NULs
// ("GAME_0001\0\0"), and looks saves up by that whole string: the name as shown (up to the first NUL) matched against
// the saves there, so a short name is found (and an import of it is seen as already there).
std::optional<std::string> StoredName(const ymir::bup::BackupMemory &memory, std::string_view name) {
    for (const auto &f : memory.List()) {
        const auto &stored = f.header.filename;
        if (Field(reinterpret_cast<const uint8_t *>(stored.data()), stored.size()) == name) {
            return stored;
        }
    }
    return std::nullopt;
}

} // namespace

extern "C" {

RETRO_API int retro_bup_list(const char *path, YmirBupEntry *out, int max, int *used_blocks, int *total_blocks) {
    try {
        ymir::bup::BackupMemory memory;
        if (!OpenBackup(path, false, memory)) {
            return -1;
        }
        auto files = memory.List();
        std::ranges::sort(files, {}, [](const auto &f) { return f.header.filename; });
        if (used_blocks) {
            *used_blocks = int(memory.GetUsedBlocks());
        }
        if (total_blocks) {
            *total_blocks = int(memory.GetTotalBlocks());
        }
        int n = 0;
        for (const auto &f : files) {
            if (n >= max || !out) {
                break;
            }
            YmirBupEntry &e = out[n++];
            std::memset(&e, 0, sizeof(e));
            std::snprintf(e.name, sizeof(e.name), "%s", f.header.filename.c_str());
            std::snprintf(e.comment, sizeof(e.comment), "%s", f.header.comment.c_str());
            e.language = uint8_t(f.header.language);
            e.date = f.header.date;
            e.size = f.size;
            e.blocks = f.numBlocks;
        }
        return n;
    } catch (const std::exception &e) {
        Log(RETRO_LOG_ERROR, "backup memory %s: %s", path, e.what());
        return -1;
    }
}

RETRO_API bool retro_bup_delete(const char *path, const char *name) {
    try {
        ymir::bup::BackupMemory memory;
        if (!name || !OpenBackup(path, true, memory)) {
            return false;
        }
        const auto stored = StoredName(memory, name);
        return stored && memory.Delete(*stored);
    } catch (const std::exception &) {
        return false;
    }
}

RETRO_API bool retro_bup_export(const char *path, const char *name, const char *file) {
    try {
        ymir::bup::BackupMemory memory;
        if (!name || !file || !OpenBackup(path, false, memory)) {
            return false;
        }
        const auto stored = StoredName(memory, name);
        if (!stored) {
            return false;
        }
        const auto save = memory.Export(*stored);
        const auto info = memory.GetInfo(*stored);
        if (!save || !info) {
            return false;
        }
        // the standard BUP layout ("Vmem"), as Ymir's own app writes it
        const std::string temp = std::string(file) + ".tmp";
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            out.write("Vmem", 4);
            for (int i = 0x04; i <= 0x0F; ++i) {
                out.put(0);
            }
            char field[12] = {};
            std::memcpy(field, save->header.filename.data(), std::min<size_t>(save->header.filename.size(), 11));
            out.write(field, 12);
            std::memset(field, 0, sizeof(field));
            std::memcpy(field, save->header.comment.data(), std::min<size_t>(save->header.comment.size(), 10));
            out.write(field, 11);
            out.put(char(save->header.language));
            PutBE32(out, save->header.date);
            PutBE32(out, uint32_t(save->data.size()));
            out.put(char(info->numRawBlocks >> 8));
            out.put(char(info->numRawBlocks));
            out.put(0);
            out.put(0);
            PutBE32(out, save->header.date);
            for (int i = 0x38; i <= 0x3F; ++i) {
                out.put(0);
            }
            out.write(reinterpret_cast<const char *>(save->data.data()), std::streamsize(save->data.size()));
            if (!out) {
                return false;
            }
        }
        std::error_code error;
        fs::rename(temp, file, error);
        return !error;
    } catch (const std::exception &) {
        return false;
    }
}

RETRO_API int retro_bup_import(const char *path, const char *file, bool overwrite) {
    try {
        std::ifstream in(file, std::ios::binary);
        std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        ymir::bup::BackupFile save;
        if (bytes.size() >= 0x40 && std::memcmp(bytes.data(), "Vmem", 4) == 0) {
            // the standard BUP layout
            save.header.filename = Field(&bytes[0x10], 11);
            save.header.comment = Field(&bytes[0x1C], 10);
            save.header.language = ymir::bup::Language(bytes[0x27]);
            save.header.date = GetBE32(&bytes[0x28]);
            const uint32_t size = GetBE32(&bytes[0x2C]);
            if (size_t(size) + 0x40 > bytes.size()) {
                return YMIR_BUP_NOT_A_SAVE;
            }
            save.data.assign(bytes.begin() + 0x40, bytes.begin() + 0x40 + size);
        } else if (bytes.size() >= 0x22 && std::memcmp(bytes.data(), "YmBP", 4) == 0) {
            // Ymir's own
            save.header.filename = Field(&bytes[0x04], 11);
            save.header.language = ymir::bup::Language(bytes[0x0F]);
            save.header.comment = Field(&bytes[0x10], 10);
            save.header.date = GetLE32(&bytes[0x1A]);
            const uint32_t size = GetLE32(&bytes[0x1E]);
            if (size_t(size) + 0x22 > bytes.size()) {
                return YMIR_BUP_NOT_A_SAVE;
            }
            save.data.assign(bytes.begin() + 0x22, bytes.begin() + 0x22 + size);
        } else {
            return YMIR_BUP_NOT_A_SAVE;
        }
        if (save.header.filename.empty()) {
            return YMIR_BUP_NOT_A_SAVE;
        }
        ymir::bup::BackupMemory memory;
        if (!OpenBackup(path, true, memory)) {
            return YMIR_BUP_ERROR;
        }
        if (const auto stored = StoredName(memory, save.header.filename)) {
            save.header.filename = *stored; // one of that name is there: Ymir sees it as the same save
        }
        switch (memory.Import(save, overwrite)) {
        case ymir::bup::BackupFileImportResult::Imported: return YMIR_BUP_IMPORTED;
        case ymir::bup::BackupFileImportResult::Overwritten: return YMIR_BUP_OVERWRITTEN;
        case ymir::bup::BackupFileImportResult::FileExists: return YMIR_BUP_EXISTS;
        case ymir::bup::BackupFileImportResult::NoSpace: return YMIR_BUP_NO_SPACE;
        }
        return YMIR_BUP_ERROR;
    } catch (const std::exception &) {
        return YMIR_BUP_ERROR;
    }
}

// Not yet: cheats (the frontend's are PS1 codes) and memory for achievements (milestone 4).
RETRO_API void retro_cheat_reset(void) {}
RETRO_API void retro_cheat_set(unsigned, bool, const char *) {}
RETRO_API void *retro_get_memory_data(unsigned) {
    return nullptr;
}
RETRO_API size_t retro_get_memory_size(unsigned) {
    return 0;
}

} // extern "C"
