/*
 * OdinStation - Odin's Gaelco 3D board (Radikal Bikers, Speed Up, Surf Planet, Football Power) and Gaelco's C82 board
 * (Rolling Extreme) as a libretro core, so
 * the Station host (src/core/host.c) runs it as it runs every other app's emulator. tools/build-odin.sh builds it
 * with Odin's machine code into one archive and renames the retro_* functions odin_retro_*.
 *
 * Odin is by Reda Cherif-Touil (https://github.com/Tovarichtch/Odin, GPL-3.0-or-later), in third_party/odin. This
 * file only calls its board (machine/boards/gaelco3d), its game list (odin-games.json) and its ROM loader; the
 * desktop program's host (SDL, its menus, its OpenGL renderer) is left out. The Gaelco boards draw their own picture
 * on the CPU (576 x 432, 512 x 384), as Odin does at 1x. The Hikaru is drawn by Odin's Vulkan renderer on the Station
 * host's GPU, through libretro's Vulkan hardware rendering (vk_create_device, vk_hand_over).
 *
 * The PowerVR board (ATV Track, Smashing Drive, Gaelco Football) is drawn the same way (PmxBoard).
 *
 * Not yet: Football Power's and Gaelco Football's ball kicks
 * (Odin's BallKick); the cabinet link; force feedback; the EEPROM/NAND settings Odin keeps in kept.bin.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <algorithm>
#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <filesystem>

#include <miniz.h>

#include "libretro.h"

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include "libretro_vulkan.h"

#include "odin/host/app/games.hpp"
#include "odin/host/app/rom_files.hpp"
#include "odin/host/audio/dac_stage.hpp"
#include "odin/host/app/user_files.hpp"
#include "odin/machine/boards/gaelco3d/gaelco3d.hpp"
#include "odin/machine/boards/hikaru/hikaru.hpp"
#include "odin/machine/boards/hikaru/hikaru_gpu.hpp"
#include "odin/machine/boards/hikaru/hikaru_draw.hpp"
#include "odin/machine/boards/rollext/rollext.hpp"
#include "odin/machine/boards/atvtrack/atvtrack.hpp"
#include "odin/host/renderer/hikaru/renderer_programs.hpp"
#include "odin/host/video/display_options.hpp"
#include "odin/machine/core/state_file.hpp"
#include "odin/host/gfx/host_graphics.hpp"
#include "odin/host/gfx/vk_common.hpp"
#include "odin/host/renderer/hikaru/drawing.hpp"
#include "odin/host/renderer/hikaru/renderer.hpp"

namespace odin {
std::vector<uint8_t> &state_memory(); /* machine/core/state_file.cpp, as cores/odin/patches/state-in-memory.patch has it */
}

namespace {

using odin::Game;
using odin::GameControl;
using odin::Gaelco3d;
using odin::Rollext;
using odin::Hikaru;
using odin::PortSwitch;
using odin::Role;

retro_environment_t environ_cb;
retro_video_refresh_t video_cb;
retro_audio_sample_batch_t audio_batch_cb;
retro_input_poll_t input_poll_cb;
retro_input_state_t input_state_cb;
retro_log_printf_t log_cb;

void say(enum retro_log_level level, const char *format, ...)
{
	char text[512];
	va_list args;

	va_start(args, format);
	std::vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	if (log_cb)
		log_cb(level, "[odin] %s\n", text);
	else
		std::fprintf(stderr, "[odin] %s\n", text);
	/* an error also goes on screen: the Station host shows the first one as the reason a game didn't start */
	if (level == RETRO_LOG_ERROR && environ_cb) {
		retro_message message{ text, 300 };
		environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE, &message);
	}
}

constexpr unsigned COIN_FRAMES = 6; /* a coin pulse, as Odin's */

/* A board of Odin's, as the core drives it: the same few calls whichever it is */
struct Board {
	virtual ~Board() = default;
	virtual void reset() = 0;
	virtual void run_frame() = 0;
	virtual const std::vector<uint32_t> &picture() const = 0; /* RGBA bytes, R first */
	virtual const std::vector<int16_t> &sound() const = 0;    /* left, right */
	virtual bool save_state(const std::string &path) = 0;
	virtual bool load_state(const std::string &path) = 0;
	virtual void set_switches(const std::array<uint16_t, 4> &switches) = 0;
	virtual void set_analog(const std::array<uint8_t, 4> &analog) = 0;
	/* A board drawn on the GPU (Hikaru): its renderer, made on the host's card (context_reset) and gone with it */
	virtual bool draws_on_gpu() const { return false; }
	virtual void attach_renderer(odin::HostGraphics *) {}
	virtual bool drew() const { return false; } /* the last frame went to the card's window image */
	unsigned width = 0, height = 0;
	double fps = 60, sample_rate = 44100;
	/* The cabinet's own pins: the coin, SERVICE and TEST */
	PortSwitch coin{}, service{}, test{};
};

/* Odin's gaelco3d_play.cpp: Radikal Bikers, Speed Up, Surf Planet, Football Power. Its picture is drawn on the CPU */
struct Gaelco3dBoard final : Board {
	explicit Gaelco3dBoard(const Game &game);
	void reset() override { board->reset(); }
	void run_frame() override { board->run_frame(); }
	const std::vector<uint32_t> &picture() const override { return board->picture(); }
	const std::vector<int16_t> &sound() const override { return board->sound(); }
	bool save_state(const std::string &path) override { return board->save_state(path); }
	bool load_state(const std::string &path) override { return board->load_state(path); }
	void set_switches(const std::array<uint16_t, 4> &switches) override { board->set_switches(switches); }
	void set_analog(const std::array<uint8_t, 4> &analog) override { board->set_analog(analog); }
	std::unique_ptr<Gaelco3d> board;
};

/* Odin's rollext_play.cpp: Rolling Extreme. Its D3PLUS-4 is drawn on the CPU; its TMS320C82 runs through Odin's code
 * generation. Its sound goes through the board's analog stages (DacStage), as Odin plays it */
struct RollextBoard final : Board {
	explicit RollextBoard(const Game &game);
	void reset() override { board->reset(); }
	void run_frame() override;
	const std::vector<uint32_t> &picture() const override { return board->picture(); }
	const std::vector<int16_t> &sound() const override { return front; }
	bool save_state(const std::string &path) override { return board->save_state(path); }
	bool load_state(const std::string &path) override { return board->load_state(path); }
	void set_switches(const std::array<uint16_t, 4> &switches) override { board->set_switches(switches); }
	void set_analog(const std::array<uint8_t, 4> &analog) override { board->set_analog({ analog[0], analog[1] }); }
	std::unique_ptr<Rollext> board;
	/* left and right through the board's front stages (rollext_play.cpp: 3.3 k, 56 k... about 8 kHz), into the
	 * amplifiers' coupling */
	static constexpr odin::DacStage::Parts FRONT{ 3300, 1e-9, 56e3, 330e-12, 56e3, 680e-12, 56e3, 100e-12 };
	static constexpr double DAC_RATE = static_cast<double>(Rollext::SOUND_CLOCK_HZ) / Rollext::SOUND_DIVIDER;
	static constexpr double COUPLING = 220e-9 * (2200.0 * 2200.0 / (2200.0 + 2200.0) + 60e3);
	odin::DacStage left{ FRONT, DAC_RATE, FRONT.r_iv, COUPLING }, right{ FRONT, DAC_RATE, FRONT.r_iv, COUPLING };
	std::vector<int16_t> front;
};

/* The host's Vulkan (libretro's hardware rendering, src/core/host.c): the core asks for a Vulkan context when a board
 * draws on the GPU, makes its device on the host's card through the negotiation (create_device: Odin's own features
 * and extensions, vk::Context::make_on), and hands the window image of Odin's drawing over each frame (set_image).
 * The device is the host's once made: its screen moves onto it and keeps it after the game. */
std::unique_ptr<odin::vk::Context> vk_card;
const retro_hw_render_interface_vulkan *vk_host;
bool hw_asked;

bool vk_create_device(retro_vulkan_context *context, VkInstance instance, VkPhysicalDevice gpu, VkSurfaceKHR surface,
                      PFN_vkGetInstanceProcAddr get_instance_proc_addr, const char **extensions, unsigned extension_count,
                      const char **, unsigned, const VkPhysicalDeviceFeatures *)
{
	std::string why;
	vk_card = odin::vk::Context::make_on(get_instance_proc_addr, instance, gpu, surface, extensions, extension_count, why);
	if (!vk_card) {
		say(RETRO_LOG_ERROR, "Odin can't draw on this GPU: %s", why.c_str());
		return false;
	}
	context->gpu = vk_card->gpu();
	context->device = vk_card->device();
	context->queue = vk_card->queue();
	context->queue_family_index = vk_card->queue_family();
	context->presentation_queue = vk_card->queue();
	context->presentation_queue_family_index = vk_card->queue_family();
	say(RETRO_LOG_INFO, "Vulkan: %s, Vulkan %u.%u, geometry shaders %s, depth format %d", vk_card->name().c_str(),
	    VK_API_VERSION_MAJOR(vk_card->api_version()), VK_API_VERSION_MINOR(vk_card->api_version()),
	    vk_card->geometry_shaders() ? "yes" : "no", static_cast<int>(vk_card->depth_format()));
	return true;
}

const retro_hw_render_context_negotiation_interface_vulkan vk_negotiation = {
	RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN,
	RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN_VERSION,
	nullptr,
	vk_create_device,
	nullptr,
};

/* Odin's HostGraphics, the door between its renderer and the card, with only what the renderer uses: its Drawing.
 * The window, the bezel, the menus and the blurs are the Station host's. */
struct LibretroGraphics final : odin::HostGraphics {
	explicit LibretroGraphics(odin::vk::Context &card) : card(card) {}
	odin::vk::Context &card;
	std::string card_name = card.name();
	const std::string &name() const override { return card_name; }
	bool vulkan() const override { return true; }
	const char *api() const override { return "Vulkan"; }
	void take_thread() override {}
	void leave_thread() override {}
	void clear_window(unsigned, unsigned) override {}
	void show_window() override {}
	bool set_waits(bool) override { return false; }
	void read(odin::HostPicture, unsigned, unsigned, uint8_t *) override {}
	odin::HostImage make_image(const SDL_Surface &, bool) override { return {}; }
	void forget_image(odin::HostImage) override {}
	void draw_bezel(odin::HostImage, unsigned, unsigned) override {}
	void draw_blurred_sides(odin::HostPicture, odin::PictureRect, unsigned, unsigned) override {}
	void draw_white_border(odin::PictureRect, unsigned, unsigned, unsigned) override {}
	void blur_background(odin::HostPicture) override {}
	void blur_window(unsigned, unsigned) override {}
	void draw_background(unsigned, unsigned, unsigned, unsigned, float) override {}
	void start_ui() override {}
	void draw_ui(ImDrawData *, unsigned, unsigned, const char *) override {}
	void stop_ui() override {}
	uint64_t ui_image(odin::HostImage) const override { return 0; }
	void ui_blocks(ImDrawList *, bool) const override {}
	void ui_levels(ImDrawList *, bool) const override {}
	std::unique_ptr<odin::Drawing> make_drawing() override { return odin::Drawing::make_vk(card); }
};
std::unique_ptr<LibretroGraphics> vk_graphics;

std::string assets_folder, saves_folder; /* the core's assets (the game list, Odin's shader lists), the saves */

/* SEGA Hikaru (main.cpp's play loop, without its Display): the board's CPUs, sound and JVS cabinet run, but its
 * 3D and 2D are drawn by Odin's renderer, which isn't in the core yet: the picture stays black. Its controls come
 * through the panel the board reads (HikaruPad), not through switches and ADC channels. */
struct HikaruBoard final : Board {
	HikaruBoard(std::unique_ptr<Hikaru> board, const Game &game, const std::string &saves);
	void reset() override { board->reset(); }
	/* As Odin's renderer does around each frame (Renderer::begin_frame, take_frame): the GPU's display list starts
	 * over. Without it the list only grows, by every frame's vertices, until memory runs out (Air Trix: a crash in
	 * operator new about a minute in). */
	void run_frame() override;
	const std::vector<uint32_t> &picture() const override { return black; }
	bool draws_on_gpu() const override { return true; }
	void attach_renderer(odin::HostGraphics *graphics) override;
	bool drew() const override { return renderer != nullptr; }
	/* What the board tells its screen, for Odin's renderer (Odin's Display) */
	struct Screen final : odin::HikaruScreen {
		odin::Renderer *renderer = nullptr;
		void list_launched() override
		{
			if (renderer)
				renderer->launch();
		}
		void before_texture_write(unsigned bank, uint32_t x, uint32_t y, uint32_t w, uint32_t h) override
		{
			if (renderer)
				renderer->invalidate_textures(bank, x, y, w, h);
		}
		void before_memory_changes() override {}
		void memory_changed() override
		{
			if (renderer)
				renderer->invalidate_textures(-1);
		}
		bool save_pictures(odin::StateFile &state) override;
		bool load_pictures(odin::StateFile &state) override;
	} screen;
	std::unique_ptr<odin::Renderer> renderer;
	const std::vector<int16_t> &sound() const override { return board->sound(false); }
	bool save_state(const std::string &path) override { return board->save_state(path); }
	bool load_state(const std::string &path) override { return board->load_state(path); }
	void set_switches(const std::array<uint16_t, 4> &) override {}
	void set_analog(const std::array<uint8_t, 4> &) override {}
	struct Pad final : odin::HikaruPanel {
		std::vector<GameControl> controls;
		bool coin_was = false;
		void read_inputs(odin::CabinetInputs &inputs) override;
	} pad;
	std::unique_ptr<Hikaru> board;
	std::vector<uint32_t> black;
};

struct Running {
	Game game;
	std::unique_ptr<Board> board;
	unsigned coin = 0;
	bool coin_was = false;
	std::vector<uint32_t> frame; /* XRGB8888 */
	std::string state_path;      /* the scratch file of earlier builds' states, removed when the game ends */
};

std::unique_ptr<Running> running;

/* The board's ROMs from the game list's sections, as Odin's gaelco3d_play.cpp lays them out */
Gaelco3d::Roms gaelco3d_roms(const Game &game)
{
	Gaelco3d::Roms roms;
	const auto take = [&game](const std::string &section) {
		const std::span<const uint8_t> bytes = game.section(section);
		return std::vector<uint8_t>(bytes.begin(), bytes.end());
	};
	unsigned slots = 4;
	for (unsigned slot = 4; slot < 8; slot++)
		if (!game.section("texture" + std::to_string(slot)).empty())
			slots = 8;

	const unsigned lanes = game.section("program2").empty() ? 2 : 4;
	roms.program.assign(0x200000, 0);
	for (unsigned lane = 0; lane < lanes; lane++) {
		const std::span<const uint8_t> bytes = game.section("program" + std::to_string(lane));
		for (size_t i = 0; i < bytes.size() && i * lanes + lane < roms.program.size(); i++)
			roms.program[i * lanes + lane] = bytes[i];
	}
	roms.tms = take("tms");
	roms.adsp = take("adsp");
	roms.texture.assign(slots * 0x400000, 0);
	for (unsigned slot = 0; slot < slots; slot++) {
		const std::span<const uint8_t> bytes = game.section("texture" + std::to_string(slot));
		std::copy_n(bytes.begin(), std::min<size_t>(bytes.size(), 0x400000), roms.texture.begin() + slot * 0x400000);
	}
	roms.texmask = take("texmask");
	roms.texmask.resize(std::max<size_t>(roms.texmask.size(), 0x80000), 0);
	roms.boot = take("boot");
	roms.pic = take("pic");
	roms.kick_sensors = game.machine == "footbpow";
	roms.m68000 = game.machine == "speedup" || game.machine == "surfplnt";
	roms.speed_up = game.machine == "speedup";
	roms.surf_planet = game.machine == "surfplnt";
	return roms;
}

Gaelco3dBoard::Gaelco3dBoard(const Game &game) : board(std::make_unique<Gaelco3d>(gaelco3d_roms(game)))
{
	board->set_name(game.name);
	board->reset();
	board->set_gpu(false, false, false); /* the board's own picture, drawn on the CPU, as Odin at 1x */
	board->set_one_picture(true);
	board->set_wide(0);
	width = Gaelco3d::WIDTH;
	height = Gaelco3d::HEIGHT;
	fps = 1e9 * Gaelco3d::HALF_LINES_PER_SECOND / (Gaelco3d::HALF_LINES_PER_FIELD * 1e9); /* 59.98 */
	sample_rate = Gaelco3d::SOUND_RATE;
	/* the pins every Gaelco 3D cabinet has (Odin's gaelco3d_play.cpp), Speed Up's elsewhere */
	const bool speedup = game.machine == "speedup";
	coin = { 2, 0 };
	service = speedup ? PortSwitch{ 3, 8 } : PortSwitch{ 2, 2 };
	test = speedup ? PortSwitch{ 3, 9 } : PortSwitch{ 2, 3 };
}

Rollext::Roms rollext_roms(const Game &game)
{
	const auto take = [&game](const std::string &section) {
		const std::span<const uint8_t> bytes = game.section(section);
		return std::vector<uint8_t>(bytes.begin(), bytes.end());
	};
	Rollext::Roms roms;
	roms.rom0 = take("rom0");
	roms.flash = take("flash");
	for (unsigned n = 0; n < roms.texture.size(); n++)
		roms.texture[n] = take("texture" + std::to_string(n));
	return roms;
}

RollextBoard::RollextBoard(const Game &game) : board(std::make_unique<Rollext>(rollext_roms(game)))
{
	board->set_name(game.name);
	/* the cabinet's mode in its EEPROM (Odin's play_rollext): the standard (upright) cabinet's value, put back only
	 * where another cabinet's was left */
	for (const Game::Cabinet &model : game.cabinets)
		if (model.eeprom_setting)
			board->set_eeprom_setting(model.eeprom_setting->byte, model.eeprom_setting->standard,
			                          model.eeprom_setting->value);
	board->reset();
	board->d3plus().set_gpu(false, false); /* the board's own picture, drawn on the CPU, as Odin at 1x */
	board->set_wide(0);
	width = Rollext::WIDTH;
	height = Rollext::HEIGHT;
	fps = 1e9 / Rollext::FRAME_NANOSECONDS;
	sample_rate = DAC_RATE;
	/* the service panel (JP10): COIN, SERVICE and TEST (rollext_play.cpp) */
	coin = { 3, 0 };
	service = { 0, 1 };
	test = { 0, 3 };
}

void RollextBoard::run_frame()
{
	board->run_frame();
	const std::vector<int16_t> &in = board->sound();
	front.resize(in.size());
	for (size_t i = 0; i + 1 < in.size(); i += 2) {
		front[i] = left(in[i]);
		front[i + 1] = right(in[i + 1]);
	}
}

/* The RetroPad button a control is pressed with: the gamepad input the game list names for it (SDL's names), else
 * its role's */
std::optional<unsigned> pad_button(const std::string &name)
{
	static const std::pair<const char *, unsigned> names[] = {
		{ "a", RETRO_DEVICE_ID_JOYPAD_B },          { "b", RETRO_DEVICE_ID_JOYPAD_A },
		{ "x", RETRO_DEVICE_ID_JOYPAD_Y },          { "y", RETRO_DEVICE_ID_JOYPAD_X },
		{ "leftshoulder", RETRO_DEVICE_ID_JOYPAD_L }, { "rightshoulder", RETRO_DEVICE_ID_JOYPAD_R },
		{ "lefttrigger", RETRO_DEVICE_ID_JOYPAD_L2 }, { "righttrigger", RETRO_DEVICE_ID_JOYPAD_R2 },
		{ "dpup", RETRO_DEVICE_ID_JOYPAD_UP },      { "dpdown", RETRO_DEVICE_ID_JOYPAD_DOWN },
		{ "dpleft", RETRO_DEVICE_ID_JOYPAD_LEFT },  { "dpright", RETRO_DEVICE_ID_JOYPAD_RIGHT },
		{ "start", RETRO_DEVICE_ID_JOYPAD_START },  { "back", RETRO_DEVICE_ID_JOYPAD_SELECT },
		{ "leftstick", RETRO_DEVICE_ID_JOYPAD_L3 }, { "rightstick", RETRO_DEVICE_ID_JOYPAD_R3 },
	};
	for (const auto &[text, id] : names)
		if (name == text)
			return id;
	return std::nullopt;
}

std::optional<unsigned> role_button(Role role)
{
	/* (a second lever's switches, Role::STICK2_*: the right stick alone, control_pressed; the D-pad is the first's) */
	switch (role) {
	case Role::START: return RETRO_DEVICE_ID_JOYPAD_START;
	case Role::SERVICE: return RETRO_DEVICE_ID_JOYPAD_R3;
	case Role::UP: case Role::STICK_UP: return RETRO_DEVICE_ID_JOYPAD_UP;
	case Role::DOWN: case Role::STICK_DOWN: return RETRO_DEVICE_ID_JOYPAD_DOWN;
	case Role::LEFT: case Role::STICK_LEFT: return RETRO_DEVICE_ID_JOYPAD_LEFT;
	case Role::RIGHT: case Role::STICK_RIGHT: return RETRO_DEVICE_ID_JOYPAD_RIGHT;
	case Role::BUTTON1: return RETRO_DEVICE_ID_JOYPAD_B;
	case Role::BUTTON2: return RETRO_DEVICE_ID_JOYPAD_A;
	case Role::BUTTON3: return RETRO_DEVICE_ID_JOYPAD_Y;
	case Role::BUTTON4: return RETRO_DEVICE_ID_JOYPAD_X;
	case Role::BUTTON5: return RETRO_DEVICE_ID_JOYPAD_L;
	case Role::BUTTON6: return RETRO_DEVICE_ID_JOYPAD_R;
	case Role::BUTTON7: return RETRO_DEVICE_ID_JOYPAD_L2;
	case Role::BUTTON8: return RETRO_DEVICE_ID_JOYPAD_R2;
	case Role::GEAR_UP: return RETRO_DEVICE_ID_JOYPAD_R;
	case Role::GEAR_DOWN: return RETRO_DEVICE_ID_JOYPAD_L;
	default: return std::nullopt;
	}
}

/* The device the frontend put in each port: a light gun in port 1 aims Brave Firefighters' nozzle (the DualSense's
 * motion sensor, src/controls.c) */
static unsigned port_device[2] = { RETRO_DEVICE_JOYPAD, RETRO_DEVICE_JOYPAD };

static bool gun_in(unsigned port)
{
	return port < 2 && (port_device[port] & RETRO_DEVICE_MASK) == RETRO_DEVICE_LIGHTGUN;
}

bool pressed(unsigned port, unsigned id)
{
	return input_state_cb(port, RETRO_DEVICE_JOYPAD, 0, id) != 0;
}

bool control_pressed(const GameControl &control)
{
	const unsigned port = control.player & 1;
	/* a cabinet's volume buttons are on no pad button: Rolling Extreme's list puts them on the D-pad, which the left
	 * stick presses too, and D-pad up held is TEST */
	if (control.id.rfind("volume", 0) == 0)
		return false;
	if (control.role == Role::GUN_OFFSCREEN && gun_in(port))
		return input_state_cb(port, RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN) != 0;
	for (const std::string &name : control.pad)
		if (const std::optional<unsigned> id = pad_button(name); id && pressed(port, *id))
			return true;
	/* a lever's switches: the D-pad, and its stick pushed past halfway (Virtual-On Force's twin sticks: the left
	 * lever on the left stick, the right one on the right stick) */
	const auto pushed = [&](unsigned index, unsigned axis, int sign) {
		return input_state_cb(port, RETRO_DEVICE_ANALOG, index, axis) * sign > 0x4000;
	};
	constexpr unsigned L = RETRO_DEVICE_INDEX_ANALOG_LEFT, R = RETRO_DEVICE_INDEX_ANALOG_RIGHT;
	constexpr unsigned X = RETRO_DEVICE_ID_ANALOG_X, Y = RETRO_DEVICE_ID_ANALOG_Y;
	bool stick = false;
	switch (control.role) {
	case Role::STICK_UP: stick = pushed(L, Y, -1); break;
	case Role::STICK_DOWN: stick = pushed(L, Y, 1); break;
	case Role::STICK_LEFT: stick = pushed(L, X, -1); break;
	case Role::STICK_RIGHT: stick = pushed(L, X, 1); break;
	case Role::STICK2_UP: stick = pushed(R, Y, -1); break;
	case Role::STICK2_DOWN: stick = pushed(R, Y, 1); break;
	case Role::STICK2_LEFT: stick = pushed(R, X, -1); break;
	case Role::STICK2_RIGHT: stick = pushed(R, X, 1); break;
	default: break;
	}
	if (stick)
		return true;
	if (const std::optional<unsigned> id = role_button(control.role))
		return pressed(port, *id);
	return false;
}

/* An analog control's ADC channel, 0 to 0xFFFF, as Odin's ControlPanel::channel makes it from a gamepad: a stick
 * from its centre, a pedal from released, turned over when the control's low end is the axis's far one */
uint16_t channel(const GameControl &control)
{
	const unsigned port = control.player & 1;
	const bool over = GameControl::turned_over(control.low);
	const auto stick = [&](unsigned index, unsigned id) {
		const int value = input_state_cb(port, RETRO_DEVICE_ANALOG, index, id);
		return static_cast<uint16_t>(std::clamp(over ? 0x8000 - value : 0x8000 + value, 0, 0xFFFF));
	};
	const auto pedal = [&](unsigned id) {
		int value = input_state_cb(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_BUTTON, id);
		if (value == 0 && pressed(port, id))
			value = 0x7FFF;
		const int word = std::max(value, 0) * 0xFFFF / 0x7FFF;
		return static_cast<uint16_t>(over ? 0xFFFF - word : word);
	};

	const auto gun = [&](unsigned id) {
		const int value = input_state_cb(port, RETRO_DEVICE_LIGHTGUN, 0, id);
		return static_cast<uint16_t>(std::clamp(over ? 0x8000 - value : 0x8000 + value, 0, 0xFFFF));
	};

	if (control.role == Role::GUN_X && gun_in(port))
		return gun(RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X);
	if (control.role == Role::GUN_Y && gun_in(port))
		return gun(RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y);
	switch (control.role) {
	case Role::STEER: case Role::STICK_X: case Role::GUN_X:
		return stick(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X);
	case Role::STICK_Y: case Role::GUN_Y:
		return stick(RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y);
	case Role::STICK2_X: return stick(RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X);
	case Role::STICK2_Y: return stick(RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y);
	case Role::ACCEL: return pedal(RETRO_DEVICE_ID_JOYPAD_R2);
	case Role::BRAKE: return pedal(RETRO_DEVICE_ID_JOYPAD_L2);
	default:
		if (control.low == GameControl::Low::RELEASED)
			return 0x0000;
		return control.low == GameControl::Low::PRESSED ? 0xFFFF : 0x8000;
	}
}

/* The board's TEST button, as Supermodel-PS5's: D-pad up held a second presses it (once a hold, for a few frames).
 * That turns on the test menu's controls too: D-pad down is SERVICE (the next item) until 20 s go by without D-pad up
 * or down. Called once a frame; `service` true when D-pad down presses SERVICE. */
struct TestButton {
	unsigned up_frames = 0, test_frames = 0, idle_frames = 0;
	bool fired = false, controls = false;
	bool frame(bool &service)
	{
		const bool up = pressed(0, RETRO_DEVICE_ID_JOYPAD_UP), down = pressed(0, RETRO_DEVICE_ID_JOYPAD_DOWN);
		if (up) {
			if (++up_frames >= 60 && !fired) {
				fired = true;
				test_frames = 8;
				if (!controls)
					say(RETRO_LOG_INFO, "test menu controls on (D-pad down: SERVICE)");
				controls = true;
			}
		} else {
			up_frames = 0;
			fired = false;
		}
		service = false;
		if (controls) {
			idle_frames = up || down ? 0 : idle_frames + 1;
			service = down;
			if (idle_frames > 20 * 60) {
				controls = false;
				say(RETRO_LOG_INFO, "test menu controls off");
			}
		}
		if (!test_frames)
			return false;
		test_frames--;
		return true;
	}
};
static TestButton test_button;

uint8_t adc(const std::array<uint8_t, 2> &span, uint16_t value)
{
	return static_cast<uint8_t>(span[0] + (span[1] - span[0]) * (value / 65535.0) + 0.5);
}

HikaruBoard::HikaruBoard(std::unique_ptr<Hikaru> made, const Game &game, const std::string &saves) : board(std::move(made))
{
	pad.controls = game.controls;
	board->set_panel(&pad);
	board->set_screen(&screen);
	if (!saves.empty())
		board->keep_in(odin::SaveFolder(saves + "/" + game.name));
	board->reset();
	width = odin::SCREEN_WIDTH;
	height = odin::SCREEN_HEIGHT;
	black.assign(size_t{ width } * height, 0xFF000000u);
	fps = 1e9 / static_cast<double>(board->frame_nanoseconds());
	sample_rate = 44100; /* the AICA's */
}

/* A frame as Odin's play loop runs it (session.cpp, Display): the renderer's display list started, the board's frame,
 * then what it left drawn into the card's window image at the hardware's size. Without a renderer the display list
 * still starts over each frame: else it only grows, by every frame's vertices, until memory runs out (Air Trix: a
 * crash in operator new about a minute in). */
void HikaruBoard::run_frame()
{
	if (!renderer) {
		odin::Antarctic &gpu = board->gpu().antarctic();
		gpu.begin_list();
		board->run_frame();
		gpu.end_open_mesh();
		return;
	}
	renderer->begin_frame();
	board->run_frame();
	renderer->take_frame(board->frame(), odin::Renderer::WIDTH, odin::Renderer::HEIGHT);
	renderer->draw_frame();
	renderer->frame_shown();
}

/* The renderer on the host's card (null: none, the card is going); the mesh programs of the game made ready first,
 * from Odin's list for it and the one kept from earlier runs, so that the game does not stutter when it first draws
 * with each */
void HikaruBoard::attach_renderer(odin::HostGraphics *graphics)
{
	screen.renderer = nullptr;
	renderer.reset();
	if (!graphics)
		return;
	odin::Renderer::Memory memory;
	memory.fb = board->framebuffer_ram();
	memory.fb_writes = &board->framebuffer_writes();
	memory.texram[0] = board->texture_ram(0);
	memory.texram[1] = board->texture_ram(1);
	odin::Renderer::Options options{};
	const std::string &game = board->game_name();
	if (!assets_folder.empty())
		if (FILE *f = std::fopen((assets_folder + "/shaders/" + game + ".txt").c_str(), "rb")) {
			std::fclose(f);
			options.programs_seed = assets_folder + "/shaders/" + game + ".txt";
		}
	if (!saves_folder.empty()) {
		std::error_code error;
		std::filesystem::create_directories(saves_folder + "/odin-shaders", error);
		std::filesystem::create_directories(saves_folder + "/odin-programs", error);
		options.programs_kept = saves_folder + "/odin-shaders/" + game + ".txt";
		options.programs_made = saves_folder + "/odin-programs";
	}
	renderer = std::make_unique<odin::Renderer>(*graphics, memory, options);
	renderer->set_gpu(&board->gpu());
	screen.renderer = renderer.get();
	unsigned total = 0;
	renderer->prepare_programs([&](unsigned done, unsigned all) { total = all; (void)done; });
	say(RETRO_LOG_INFO, "the Hikaru renderer is on the GPU (%u mesh programs made ready)", total);
}

/* The pictures the renderer keeps, one item each, then its four counters (Odin's Display::save_pictures); black
 * ones while there is no renderer, so that a state has the same items either way */
bool HikaruBoard::Screen::save_pictures(odin::StateFile &state)
{
	std::vector<uint8_t> pictures(odin::Renderer::PICTURES * odin::Renderer::PICTURE_SIZE);
	odin::Renderer::Counters counters = {};
	if (renderer)
		renderer->save(pictures, counters);
	for (unsigned i = 0; i < odin::Renderer::PICTURES; i++)
		if (!state.put(&pictures[i * odin::Renderer::PICTURE_SIZE], static_cast<uint32_t>(odin::Renderer::PICTURE_SIZE)))
			return false;
	return state.put(counters.num_lists) && state.put(counters.shown) && state.put(counters.next) &&
	       state.put(counters.launched);
}

bool HikaruBoard::Screen::load_pictures(odin::StateFile &state)
{
	std::vector<uint8_t> pictures(odin::Renderer::PICTURES * odin::Renderer::PICTURE_SIZE);
	odin::Renderer::Counters counters = {};
	for (unsigned i = 0; i < odin::Renderer::PICTURES; i++)
		if (!state.get(&pictures[i * odin::Renderer::PICTURE_SIZE], static_cast<uint32_t>(odin::Renderer::PICTURE_SIZE)))
			return false;
	if (!state.get(counters.num_lists) || !state.get(counters.shown) || !state.get(counters.next) ||
	    !state.get(counters.launched))
		return false;
	if (renderer)
		renderer->load(pictures, counters);
	return true;
}

/* libretro's context_reset: the host's card is ready (vk_create_device made the device), the renderer goes on it */
void vk_context_reset()
{
	vk_host = nullptr;
	if (!environ_cb(RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE, &vk_host) || !vk_host ||
	    vk_host->interface_type != RETRO_HW_RENDER_INTERFACE_VULKAN || !vk_card) {
		say(RETRO_LOG_WARN, "no Vulkan interface from the host: the picture stays black");
		vk_host = nullptr;
		return;
	}
	vk_graphics = std::make_unique<LibretroGraphics>(*vk_card);
	if (running)
		running->board->attach_renderer(vk_graphics.get());
}

void vk_context_destroy()
{
	if (running)
		running->board->attach_renderer(nullptr);
	vk_graphics.reset();
	vk_card.reset();
	vk_host = nullptr;
}

/* The frame Odin drew, in the card's window image, to the host: made readable by its shaders, the commands sent,
 * the image handed over */
bool vk_hand_over()
{
	if (!vk_host || !vk_card)
		return false;
	odin::vk::Image &window = vk_card->window_image();
	if (!window.image)
		return false;
	vk_card->barrier(vk_card->commands(), window, odin::vk::SAMPLED);
	vk_card->end_frame({});
	retro_vulkan_image image{};
	image.image_view = window.view;
	image.image_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	image.create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
	image.create_info.image = window.image;
	image.create_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
	image.create_info.format = VK_FORMAT_R8G8B8A8_UNORM;
	image.create_info.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
	vk_host->set_image(vk_host->handle, &image, 0, nullptr, vk_card->queue_family());
	return true;
}

/* Gaelco's PowerVR board (Odin's atvtrack_play.cpp): ATV Track, Gaelco Football (REF. 020419), Smashing Drive
 * (REF. 010131). Two SH-4s through Odin's code generation; the Neon 250's scenes drawn by Odin's Vulkan drawing
 * (draw_pmx) on the host's GPU, as the Hikaru's. Its sound: the DAC's left and right (the woofer channel is not mixed
 * in yet). Gaelco Football's balls are not in yet. */
struct PmxBoard final : Board {
	PmxBoard(const Game &game, const std::string &saves);
	~PmxBoard() override
	{
		if (!kept.empty())
			board->save_kept(kept);
	}
	void reset() override { board->reset(); }
	void run_frame() override;
	const std::vector<uint32_t> &picture() const override { return black; }
	const std::vector<int16_t> &sound() const override { return board->sound(); }
	bool save_state(const std::string &path) override { return board->save_state(path); }
	bool load_state(const std::string &path) override { return board->load_state(path); }
	void set_switches(const std::array<uint16_t, 4> &switches) override
	{
		std::array<uint8_t, 4> bytes{};
		for (unsigned i = 0; i < 4; i++)
			bytes[i] = static_cast<uint8_t>(switches[i]);
		/* Smashing Drive's volume, set at each power-on as an operator would (Odin's start_volume, standard 75):
		 * VOLUME - held down to 0, then VOLUME + */
		const unsigned frame = board->frame(), up_from = VOLUME_FROM + volume_down + VOLUME_GAP;
		if (volume_down && frame >= VOLUME_FROM && frame < VOLUME_FROM + volume_down)
			bytes[0] |= 1u << 2;
		else if (volume_down && frame >= up_from && frame < up_from + volume_up)
			bytes[0] |= 1u << 0;
		board->set_switches(bytes);
	}
	void set_analog(const std::array<uint8_t, 4> &analog) override { board->set_analog(analog); }
	bool draws_on_gpu() const override { return true; }
	void attach_renderer(odin::HostGraphics *graphics) override;
	bool drew() const override { return drawing != nullptr; }

	static constexpr unsigned VOLUME_FROM = 60, VOLUME_DOWN_FRAMES = 200, VOLUME_GAP = 10, VOLUME_UP_STANDARD = 147;
	std::unique_ptr<odin::AtvTrack> board;
	std::unique_ptr<odin::Drawing> drawing;
	std::string kept, game_name;
	unsigned volume_down = 0, volume_up = 0;
	std::vector<uint32_t> black;
};

std::unique_ptr<odin::AtvTrack> make_pmx_board(const Game &game)
{
	if (game.machine == "smashdrv") {
		const std::span<const uint8_t> program = game.section("program");
		return std::make_unique<odin::Ref010131>(
			odin::AtvTrack::rom_of(game.section("sdra"), game.section("sdrb"), game.section("sdrc")),
			std::vector<uint8_t>(program.begin(), program.end()));
	}
	std::array<std::vector<uint8_t>, odin::NandBank::CHIPS> nand;
	for (unsigned c = 0; c < odin::NandBank::CHIPS; c++) {
		const std::span<const uint8_t> chip = game.section("nand" + std::to_string(c));
		nand[c].assign(chip.begin(), chip.end());
	}
	return std::make_unique<odin::Ref020419>(std::move(nand), game.section("fpga"));
}

PmxBoard::PmxBoard(const Game &game, const std::string &saves) : board(make_pmx_board(game)), game_name(game.name)
{
	board->set_name(game.name);
	board->set_verbose(false);
	board->set_motion_platform(game.motion_platform);
	if (!saves.empty()) {
		std::error_code error;
		std::filesystem::create_directories(saves + "/" + game.name, error);
		kept = saves + "/" + game.name + "/kept.bin";
		board->load_kept(kept);
	}
	board->reset();
	board->set_wide(0);
	if (game.machine == "smashdrv") {
		volume_down = VOLUME_DOWN_FRAMES;
		volume_up = VOLUME_UP_STANDARD;
	}
	width = odin::Pmx1::WIDTH;
	height = odin::Pmx1::HEIGHT;
	black.assign(size_t{ width } * height, 0xFF000000u);
	/* a frame is one of the DAC feed's, 59.39 a second in the three games (AtvTrack::run_frame): at 60 the game ran
	 * 1% fast, and its sound came faster than the host played it (ATV Track's queue grew to 200 ms) */
	fps = 59.39;
	sample_rate = odin::AtvTrack::DAC_RATE;
	/* the operator panel, the same pins on every board (atvtrack_play.cpp) */
	coin = { 0, 5 };
	service = { 0, 1 };
	test = { 0, 3 };
}

/* The Neon 250's drawing on the host's card (null: none, the card is going), the programs of the game's lists made
 * ready first (Odin's Display::attach_scenes) */
void PmxBoard::attach_renderer(odin::HostGraphics *graphics)
{
	drawing.reset();
	if (!graphics)
		return;
	drawing = graphics->make_drawing();
	std::string seed, kept_list;
	if (!assets_folder.empty())
		seed = assets_folder + "/shaders/" + game_name + ".txt";
	if (!saves_folder.empty()) {
		std::error_code error;
		std::filesystem::create_directories(saves_folder + "/odin-shaders", error);
		std::filesystem::create_directories(saves_folder + "/odin-programs", error);
		kept_list = saves_folder + "/odin-shaders/" + game_name + ".txt";
		drawing->keep_programs_in(saves_folder + "/odin-programs");
	}
	std::vector<uint64_t> keys;
	for (const std::string *list : { &seed, &kept_list }) {
		if (list->empty())
			continue;
		if (FILE *f = std::fopen(list->c_str(), "rb"))
			std::fclose(f);
		else
			continue;
		for (const uint64_t key : odin::read_pmx_list(*list))
			if (std::find(keys.begin(), keys.end(), key) == keys.end())
				keys.push_back(key);
	}
	drawing->set_size(1, 0);
	drawing->prepare_pmx(keys, [](unsigned, unsigned) {});
	if (!kept_list.empty())
		drawing->list_pmx_in(kept_list);
	say(RETRO_LOG_INFO, "the PowerVR scenes are drawn on the GPU (%u programs made ready: %u read back, %u compiled)",
	    static_cast<unsigned>(keys.size()), drawing->programs_read_back(), drawing->programs_compiled());
}

/* A frame as atvtrack_play.cpp runs it: the board's frame, then its scene drawn when it rendered one, and the
 * picture into the card's window image at the hardware's size (black while the DAC blanks) */
void PmxBoard::run_frame()
{
	const odin::DisplayUpscaleMode look = drawing && drawing->draws_native() ? odin::DisplayUpscaleMode::NATIVE
	                                                                       : odin::DisplayUpscaleMode::SNAP;
	board->set_look(1, static_cast<unsigned>(look), drawing && drawing->sorts_per_pixel());
	board->run_frame();
	odin::PmxScene scene = board->take_scene();
	if (!drawing || !vk_card)
		return;
	if (scene.rendered)
		drawing->draw_pmx(scene, 1);
	if (board->dac_blanked()) {
		odin::vk::Image &window = vk_card->window_image(width, height);
		vk_card->clear(vk_card->commands(), window, VkClearColorValue{ { 0.0f, 0.0f, 0.0f, 1.0f } });
	} else {
		drawing->present(odin::picture_rect(width, height), width, height);
	}
}

/* The JVS cabinet from the pads: a player word's high byte START, SERVICE, UP, DOWN, LEFT, RIGHT, PUSH1, PUSH2 and
 * the rest as the game list wires each control; the analog channels 0x8000 at the centre (hikaru_host.hpp). Select
 * drops a coin, D-pad up held is TEST (TestButton), R3 the player's SERVICE */
void HikaruBoard::Pad::read_inputs(odin::CabinetInputs &in)
{
	in = {};
	for (uint16_t &channel : in.jvs_analog)
		channel = 0x8000;
	const bool coin = pressed(0, RETRO_DEVICE_ID_JOYPAD_SELECT) || pressed(1, RETRO_DEVICE_ID_JOYPAD_SELECT);
	in.jvs_coin[0] = coin && !coin_was;
	coin_was = coin;
	bool service = false;
	if (test_button.frame(service))
		in.jvs_system |= 0x80;
	if (service)
		in.jvs_player[0] |= 0x4000;
	for (unsigned player = 0; player < 2; player++)
		if (pressed(player, RETRO_DEVICE_ID_JOYPAD_R3) && !gun_in(player)) /* (with the gun, R3 centres its aim) */
			in.jvs_player[player] |= 0x4000;
	for (const GameControl &control : controls) {
		if (control.type == GameControl::Type::ANALOG) {
			if (control.analog < 8)
				in.jvs_analog[control.analog] = channel(control);
			continue;
		}
		if (control.button.mask && control_pressed(control))
			in.jvs_player[control.button.player & 1] |= control.button.mask;
	}
}

/* The cabinet's switches and ADC channels from the two pads (Odin's Gaelco3dGame::read_controls, without the balls).
 * Select drops a coin, D-pad up held is TEST (TestButton), R3 the player's SERVICE. */
void read_controls(Running &r)
{
	std::array<uint16_t, 4> switches{};
	std::array<uint8_t, 4> analog{ 0x80, 0x80, 0x80, 0x80 };
	const auto close = [&](PortSwitch pin) { switches[pin.group] = static_cast<uint16_t>(switches[pin.group] | 1u << pin.bit); };

	input_poll_cb();
	const bool coin = pressed(0, RETRO_DEVICE_ID_JOYPAD_SELECT) || pressed(1, RETRO_DEVICE_ID_JOYPAD_SELECT);
	if (coin && !r.coin_was)
		r.coin = COIN_FRAMES;
	r.coin_was = coin;
	if (r.coin > 0) {
		close(r.board->coin);
		r.coin--;
	}
	bool service = false;
	if (test_button.frame(service))
		close(r.board->test);
	if (service || pressed(0, RETRO_DEVICE_ID_JOYPAD_R3))
		close(r.board->service);
	for (const GameControl &control : r.game.controls) {
		if (control.port && control.type != GameControl::Type::ANALOG && control_pressed(control))
			close(*control.port);
		if (control.span)
			analog[control.analog & 3] = adc(*control.span, channel(control));
	}
	for (const PortSwitch pin : r.game.grounded_pins)
		close(pin);
	for (const unsigned ch : r.game.grounded_analog)
		analog[ch & 3] = 0;
	r.board->set_switches(switches);
	r.board->set_analog(analog);
}

std::string folder_of(const std::string &path)
{
	const size_t slash = path.find_last_of("/\\");
	return slash == std::string::npos ? "." : path.substr(0, slash);
}

std::string set_of(const std::string &path)
{
	std::string name = path.substr(path.find_last_of("/\\") + 1);
	const size_t dot = name.find_last_of('.');
	if (dot != std::string::npos)
		name.resize(dot);
	return name;
}

std::string env_folder(unsigned cmd)
{
	const char *dir = nullptr;
	if (environ_cb && environ_cb(cmd, &dir) && dir && *dir)
		return dir;
	return {};
}

} /* namespace */

/* Odin's switches (common/env.hpp reads them from the environment), for tests on the console without a new build:
 * <data root>/odin-env.txt, a NAME=value a line (ODIN_SH4_TRANSLATE=0: the SH-4s interpreted), set before the board
 * is made. Lines starting with # are left out. */
static void apply_env_file(const std::string &saves)
{
	if (saves.empty())
		return;
	const std::string path = std::filesystem::path(saves).parent_path().string() + "/odin-env.txt";
	FILE *f = std::fopen(path.c_str(), "r");
	if (!f)
		return;
	char line[256];
	while (std::fgets(line, sizeof(line), f)) {
		std::string text(line);
		while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
			text.pop_back();
		const size_t eq = text.find('=');
		if (text.empty() || text[0] == '#' || eq == std::string::npos || eq == 0)
			continue;
		setenv(text.substr(0, eq).c_str(), text.substr(eq + 1).c_str(), 1);
		say(RETRO_LOG_INFO, "env: %s (from %s)", text.c_str(), path.c_str());
	}
	std::fclose(f);
}

/* The frames run since the game started, for the log lines of Odin's own (odinstation_sh4_drop_note) */
static unsigned long long frames_run;

/* cores/odin/patches/sh4-drop-note.patch: an SH-4 drops all its kept blocks and starts its generated code over */
extern "C" void odinstation_sh4_drop_note(const void *cpu, const void *code, unsigned code_used, unsigned blocks,
                                          unsigned ops, unsigned long long dropped)
{
	say(RETRO_LOG_INFO, "sh4 %p: blocks dropped at frame %llu (drop %llu): %u blocks, %u steps, %u KB of code at %p",
	    cpu, frames_run, dropped, blocks, ops, code_used >> 10, code);
}

extern "C" void odinstation_exec_note(const char *what, void *base, size_t bytes)
{
	const uintptr_t at = reinterpret_cast<uintptr_t>(base);
	say(RETRO_LOG_INFO, "exec: %s, %zu KB at 0x%llx-0x%llx", what, bytes >> 10, static_cast<unsigned long long>(at),
	    static_cast<unsigned long long>(at + bytes));
}

/* The sets a game takes files from (its own first, then its parent's, the BIOS, the shared ones), one per line, for
 * the frontend to copy from an NFS share before the game starts (src/main.c). The count; 0 when the game isn't in
 * the list. */
extern "C" int retro_odinstation_sets_of(const char *list_path, const char *name, char *out, size_t size)
{
	if (size)
		out[0] = '\0';
	odin::GameList list;
	if (!list_path || !name || !list.load(list_path) || !list.has(name))
		return 0;
	std::vector<std::string> sets{ name };
	auto add = [&sets](const std::string &set) {
		if (!set.empty() && std::find(sets.begin(), sets.end(), set) == sets.end())
			sets.push_back(set);
	};
	const std::map<std::string, std::string> parents = list.parents();
	if (auto it = parents.find(name); it != parents.end())
		add(it->second);
	odin::RomFiles none("", ""); /* nothing there: every file is missing, with the set it is kept in */
	for (const odin::RomFiles::File &file : list.missing(none, name)) {
		add(file.set_of(name));
		add(file.parent);
	}
	std::string text;
	for (const std::string &set : sets)
		text += set + "\n";
	std::snprintf(out, size, "%s", text.c_str());
	return static_cast<int>(sets.size());
}

extern "C" {

RETRO_API unsigned retro_api_version(void) { return RETRO_API_VERSION; }

RETRO_API void retro_set_environment(retro_environment_t cb)
{
	environ_cb = cb;
	retro_log_callback log{};
	if (cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &log))
		log_cb = log.log;
	bool no_game = false;
	cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &no_game);
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
RETRO_API void retro_set_audio_sample(retro_audio_sample_t) {}
RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_batch_cb = cb; }
RETRO_API void retro_set_input_poll(retro_input_poll_t cb) { input_poll_cb = cb; }
RETRO_API void retro_set_input_state(retro_input_state_t cb) { input_state_cb = cb; }
RETRO_API void retro_init(void) {}
RETRO_API void retro_deinit(void) { running.reset(); }
RETRO_API void retro_set_controller_port_device(unsigned port, unsigned device)
{
	if (port < 2)
		port_device[port] = device;
}

RETRO_API void retro_get_system_info(struct retro_system_info *info)
{
	std::memset(info, 0, sizeof(*info));
	info->library_name = "Odin";
	info->library_version = ODIN_CORE_VERSION;
	info->valid_extensions = "zip|7z";
	info->need_fullpath = true; /* Odin opens the set and its shared sets itself */
	info->block_extract = true;
}

RETRO_API void retro_get_system_av_info(struct retro_system_av_info *info)
{
	std::memset(info, 0, sizeof(*info));
	const Board *board = running ? running->board.get() : nullptr;
	info->geometry.base_width = info->geometry.max_width = board ? board->width : Gaelco3d::WIDTH;
	info->geometry.base_height = info->geometry.max_height = board ? board->height : Gaelco3d::HEIGHT;
	info->geometry.aspect_ratio = 4.0f / 3.0f;
	info->timing.fps = board ? board->fps : 60.0;
	info->timing.sample_rate = board ? board->sample_rate : Gaelco3d::SOUND_RATE;
}

/* Rolling Extreme's roe.ic17: Odin wants MAME's current dump (CRC 30f51686); older MAME sets hold an earlier dump
 * (CRC a52bf5a1) with one bit wrong, which the game's own ROM check finds (Odin's INSTALL). The two CRCs differ by
 * that one bit alone, and CRC-32 is linear, so it is found from them: byte 0x2EB439, bit 3 (the check's sum is 8 off,
 * DC65 for DC6D). A set with the old dump is unpacked once into <saves>/odin-repaired/rollext/ with that bit put
 * right, and the game is loaded from there. The repaired file's CRC is checked before it is used. */
constexpr uint32_t ROE_IC17_OLD = 0xA52BF5A1, ROE_IC17_GOOD = 0x30F51686;
constexpr size_t ROE_IC17_SIZE = 8u << 20, ROE_IC17_BYTE = 0x2EB439;
constexpr uint8_t ROE_IC17_BIT = 1u << 3;

/* The folder holding the repaired set, or empty when the set has no old dump (or it can't be repaired) */
static std::string repair_rollext(const std::string &zip_path, const std::string &saves)
{
	mz_zip_archive zip{};
	if (!mz_zip_reader_init_file(&zip, zip_path.c_str(), 0))
		return {};
	const mz_uint count = mz_zip_reader_get_num_files(&zip);
	int old_dump = -1;
	for (mz_uint i = 0; i < count; i++) {
		mz_zip_archive_file_stat st;
		if (mz_zip_reader_file_stat(&zip, i, &st) && st.m_uncomp_size == ROE_IC17_SIZE && st.m_crc32 == ROE_IC17_OLD)
			old_dump = static_cast<int>(i);
	}
	if (old_dump < 0) {
		mz_zip_reader_end(&zip);
		return {};
	}

	const std::string root = (saves.empty() ? std::filesystem::path(zip_path).parent_path().string() : saves) +
	                         "/odin-repaired";
	const std::string folder = root + "/rollext";
	std::error_code error;
	std::filesystem::create_directories(folder, error);
	bool ok = true;
	for (mz_uint i = 0; i < count && ok; i++) {
		mz_zip_archive_file_stat st;
		if (!mz_zip_reader_file_stat(&zip, i, &st) || st.m_is_directory)
			continue;
		std::string name = st.m_filename;
		name = name.substr(name.find_last_of('/') + 1);
		const std::string out = folder + "/" + (static_cast<int>(i) == old_dump ? std::string("roe.ic17") : name);
		if (std::filesystem::file_size(out, error) == st.m_uncomp_size && static_cast<int>(i) != old_dump)
			continue; /* unpacked before */
		if (static_cast<int>(i) != old_dump) {
			ok = mz_zip_reader_extract_to_file(&zip, i, out.c_str(), 0);
			continue;
		}
		std::vector<uint8_t> bytes(ROE_IC17_SIZE);
		ok = mz_zip_reader_extract_to_mem(&zip, i, bytes.data(), bytes.size(), 0);
		if (!ok)
			break;
		bytes[ROE_IC17_BYTE] ^= ROE_IC17_BIT;
		if (mz_crc32(MZ_CRC32_INIT, bytes.data(), bytes.size()) != ROE_IC17_GOOD) {
			say(RETRO_LOG_ERROR, "rollext: roe.ic17 couldn't be repaired");
			ok = false;
			break;
		}
		FILE *f = std::fopen(out.c_str(), "wb");
		ok = f && std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
		if (f)
			std::fclose(f);
		if (ok)
			say(RETRO_LOG_INFO, "rollext: the old dump of roe.ic17 (a52bf5a1) repaired, in %s", folder.c_str());
	}
	mz_zip_reader_end(&zip);
	return ok ? root : std::string();
}

/* Odin's game list, odin-games.json: in the core's assets folder (the app's assets, where tools/build-odin.sh's copy
 * goes), else in the system (BIOS) folder, else beside the game */
static std::string games_list(const std::string &game_folder)
{
	const std::string candidates[] = { env_folder(RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY),
		                               env_folder(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY), game_folder };
	for (const std::string &folder : candidates) {
		if (folder.empty())
			continue;
		const std::string path = folder + "/odin-games.json";
		if (FILE *f = std::fopen(path.c_str(), "rb")) {
			std::fclose(f);
			return path;
		}
	}
	return game_folder + "/odin-games.json";
}

/* The game: a MAME set (<folder>/<set>.zip). Its shared sets (tms320c31 for c31boot.bin) are looked for in the same
 * folder, then in the system (BIOS) folder. */
RETRO_API bool retro_load_game(const struct retro_game_info *info)
{
	if (!info || !info->path) {
		say(RETRO_LOG_ERROR, "no game");
		return false;
	}
	const std::string system = env_folder(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY);
	const std::string saves = env_folder(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY);
	const std::string list_path = games_list(folder_of(info->path));
	const std::string name = set_of(info->path);

	apply_env_file(saves);
	saves_folder = saves;
	test_button = {};
	assets_folder = env_folder(RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY);
	odin::GameList list;
	if (!list.load(list_path)) {
		say(RETRO_LOG_ERROR, "can't read the game list %s", list_path.c_str());
		return false;
	}
	const std::string machine = list.machine(name);
	const bool powervr = machine == "atvtrack" || machine == "smashdrv";
	if (!odin::gaelco3d_machine(machine) && !odin::rollext_machine(machine) && machine != "hikaru" && !powervr) {
		say(RETRO_LOG_ERROR, "%s: %s", name.c_str(),
		    machine.empty() ? "not in Odin's game list" : ("its board (" + machine + ") isn't in OdinStation yet").c_str());
		return false;
	}

	std::string roms = folder_of(info->path);
	if (name == "rollext")
		if (const std::string repaired = repair_rollext(info->path, saves); !repaired.empty())
			roms = repaired;
	odin::RomFiles files(roms, system);
	for (const odin::RomFiles::File &file : list.missing(files, name))
		say(RETRO_LOG_ERROR, "%s is missing %s (from the set %s.zip)", name.c_str(), file.name.c_str(), file.set_of(name).c_str());
	std::optional<Game> game = list.load_game(files, name);
	if (!game) {
		say(RETRO_LOG_ERROR, "%s: its files aren't all there", name.c_str());
		return false;
	}

	retro_pixel_format format = RETRO_PIXEL_FORMAT_XRGB8888;
	if (!environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
		say(RETRO_LOG_ERROR, "the frontend has no XRGB8888");
		return false;
	}

	auto r = std::make_unique<Running>();
	r->game = std::move(*game);
	if (r->game.machine == "hikaru") {
		std::unique_ptr<Hikaru> hikaru = Hikaru::make(r->game, false);
		if (!hikaru) {
			say(RETRO_LOG_ERROR, "%s: the Hikaru board couldn't be built from its files", name.c_str());
			return false;
		}
		r->board = std::make_unique<HikaruBoard>(std::move(hikaru), r->game, saves);
	} else if (powervr)
		r->board = std::make_unique<PmxBoard>(r->game, saves);
	else if (odin::rollext_machine(r->game.machine))
		r->board = std::make_unique<RollextBoard>(r->game);
	else
		r->board = std::make_unique<Gaelco3dBoard>(r->game);
	r->frame.assign(size_t{ r->board->width } * r->board->height, 0);
	/* A board drawn on the GPU asks the host for Vulkan; refused, it runs with a black picture */
	hw_asked = false;
	if (r->board->draws_on_gpu()) {
		retro_hw_render_callback hw{};
		hw.context_type = RETRO_HW_CONTEXT_VULKAN;
		hw.version_major = VK_API_VERSION_1_3;
		hw.context_reset = vk_context_reset;
		hw.context_destroy = vk_context_destroy;
		hw_asked = environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw) &&
		           environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE,
		                      const_cast<retro_hw_render_context_negotiation_interface_vulkan *>(&vk_negotiation));
		if (!hw_asked)
			say(RETRO_LOG_WARN, "the host has no Vulkan for the core: the picture stays black");
	}
	r->state_path = (saves.empty() ? folder_of(info->path) : saves) + "/" + name + ".odin-state.tmp";
	frames_run = 0;
	running = std::move(r);
	say(RETRO_LOG_INFO, "%s (%s) started", running->game.title.c_str(), running->game.machine.c_str());
	return true;
}

RETRO_API bool retro_load_game_special(unsigned, const struct retro_game_info *, size_t) { return false; }

RETRO_API void retro_unload_game(void)
{
	if (running) {
		std::remove(running->state_path.c_str());
		running->board->attach_renderer(nullptr);
	}
	running.reset();
	vk_graphics.reset();
	vk_card.reset();
	vk_host = nullptr;
}

RETRO_API unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

RETRO_API void retro_reset(void)
{
	if (running)
		running->board->reset();
}

static void send_picture(Running &r);

RETRO_API void retro_run(void)
{
	if (!running)
		return;
	Running &r = *running;

	frames_run++;
	read_controls(r);
	r.board->run_frame();
	if (r.board->drew() && vk_hand_over())
		video_cb(RETRO_HW_FRAME_BUFFER_VALID, odin::Renderer::WIDTH, odin::Renderer::HEIGHT, 0);
	else
		send_picture(r);

	const std::vector<int16_t> &sound = r.board->sound(); /* left, right */
	if (audio_batch_cb && sound.size() >= 2)
		audio_batch_cb(sound.data(), sound.size() / 2);
}

/* A picture drawn on the CPU to the host */
static void send_picture(Running &r)
{
	/* RGBA bytes (R first in memory) to XRGB8888 */
	const std::vector<uint32_t> &picture = r.board->picture();
	const size_t n = std::min(picture.size(), r.frame.size());
	for (size_t i = 0; i < n; i++) {
		const uint32_t p = picture[i];
		r.frame[i] = (p & 0xFFu) << 16 | (p & 0xFF00u) | (p >> 16 & 0xFFu);
	}
	video_cb(r.frame.data(), r.board->width, r.board->height, r.board->width * sizeof(uint32_t));
}

/* Save states: Odin's board writes them as a file would be, into memory (the path "memory:",
 * cores/odin/patches/state-in-memory.patch), not through a scratch file on the disk: the host writes them itself.
 * The size is measured by saving a whole state, so the state saved for the size is kept for a save of the same
 * frame that follows. */
static std::vector<uint8_t> last_state;
static unsigned long long last_state_frame = ~0ull;

static bool save_now()
{
	if (!running)
		return false;
	if (last_state_frame == frames_run && !last_state.empty())
		return true;
	last_state.clear();
	if (!running->board->save_state("memory:"))
		return false;
	last_state.swap(odin::state_memory());
	last_state_frame = frames_run;
	return !last_state.empty();
}

RETRO_API size_t retro_serialize_size(void)
{
	return save_now() ? last_state.size() + sizeof(uint32_t) + 64 * 1024 : 0; /* room for a state that grows a little */
}

RETRO_API bool retro_serialize(void *data, size_t size)
{
	if (!save_now() || last_state.size() + sizeof(uint32_t) > size)
		return false;
	const uint32_t length = static_cast<uint32_t>(last_state.size());
	std::memcpy(data, &length, sizeof(length));
	std::memcpy(static_cast<uint8_t *>(data) + sizeof(length), last_state.data(), last_state.size());
	last_state.clear();
	last_state.shrink_to_fit();
	last_state_frame = ~0ull;
	return true;
}

RETRO_API bool retro_unserialize(const void *data, size_t size)
{
	if (!running || size < sizeof(uint32_t))
		return false;
	uint32_t length;
	std::memcpy(&length, data, sizeof(length));
	if (length == 0 || length > size - sizeof(length))
		return false;
	std::vector<uint8_t> &memory = odin::state_memory();
	const uint8_t *bytes = static_cast<const uint8_t *>(data) + sizeof(length);
	memory.assign(bytes, bytes + length);
	const bool loaded = running->board->load_state("memory:");
	memory.clear();
	memory.shrink_to_fit();
	last_state_frame = ~0ull;
	return loaded;
}

RETRO_API void retro_cheat_reset(void) {}
RETRO_API void retro_cheat_set(unsigned, bool, const char *) {}
RETRO_API void *retro_get_memory_data(unsigned) { return nullptr; }
RETRO_API size_t retro_get_memory_size(unsigned) { return 0; }

} /* extern "C" */
