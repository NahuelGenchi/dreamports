// Plays the original of any console with a libretro core: the core is a small emulator with one way of being driven, so
// this one program drives them all, and writes what tools/gba/original.c writes, for the same tools.
//
// host CORE ROM FRAMES BUTTONS FUNCTIONS PICTURES SOUND SETS - WIDTH HEIGHT [KEY=VALUE…]
// host CORE ROM live WIDTH HEIGHT [KEY=VALUE…]
// host CORE ROM route SPEC [KEY=VALUE…]
// host CORE ROM call [KEY=VALUE…]
//
// BUTTONS holds each frame's buttons, 32 bits each, PICTURES the frames whose picture is wanted, SETS the values to write
// to the console's work memory ({ frame, address, bytes, value }, 32 bits each) and KEY=VALUE the core's settings. For
// each frame it writes to stdout: a hash of the picture (FNV-1a over each pixel's 15-bit colour, then its width and height,
// as lib/in-page.js hashes the Dreamport's), its one colour if it has only one or else -1, how many of FUNCTIONS' functions ran
// in it and their numbers in the code map, 32 bits each, or a 0 with FUNCTIONS -, and the picture if it's wanted, WIDTH x HEIGHT, cut or filled with black when the core's screen is another
// size. To SOUND it writes each frame's sample count and its samples, left and right, in the same 10-bit units as the Game
// Boy Advance's. `live` plays along with a person: each frame's buttons come in on stdin, and out goes its picture, the size
// the core's picture really has, its sample count and its samples. Its last line on stderr says what the core runs at and
// each size its picture had, from which frame, as JSON. What the core prints goes nowhere.
//
// FUNCTIONS, a file or -, is where the code map's functions are, for a core that tells the tools of every instruction it
// runs, as the NES's and the Super Nintendo's do with the tools' changes to them (fceumm.patch, snes9x.patch). ran.h says what's in it, and what the environment's
// DP_PLAYED, DP_ENTRIES and DP_REGISTERS ask to be written of what ran. The JSON on stderr then says how many instructions
// ran outside every function of FUNCTIONS, in the program under "cartridge" and outside it under "memory".
//
// The environment's DP_READS, when it's set, names a file of values to read from the console's work memory as a frame
// ends, in the order of their frames: each its frame, its address and how many bytes (32 bits each), little-endian. The
// JSON on stderr then has them, in that order, under "reads", which is how the tools learn what the original holds.
//
// `route` finds the buttons that take the game to a goal, for the route finder (tools/route.mjs): SPEC is a file that says
// what to search for, as lib/explore.h reads it, and it prints how far it has got. It needs a core that can copy its state
// out and bring it back, as nearly all can, and searches with one console, as a core is one console.
//
// On a console whose games choose their own sound's rate, as a Nintendo 64's do, the core says when it changes, and the
// environment's DP_SOUND_RATE gives the one rate the tools hear it at.
//
// On a console with a screen that's touched, as the Nintendo DS's lower one, the environment's DP_TOUCH is set, and a
// frame's 32 bits of buttons hold the touch too: bit 15 says the screen is touched, bits 16 to 23 the pixel across and
// bits 24 to 31 the pixel down, which the core reads as libretro's pointer, in pixels of that screen.
//
// A core whose console's work memory isn't at address 0, as the Nintendo DS's is at 0x02000000, says where it is
// (dreamports_memory_base), and an address to read or write is counted from there.
//
// The environment's DP_STARTS, when it's set, names a file of the processor's addresses to tell of each time play
// reaches one, with the registers and the memory the function starts from, from the same core (starts.h), for the
// function check's memories of play on the PlayStation and the PlayStation 2.
//
// The environment's DP_MEMORY and DP_SAVES, when they're set, ask for the console's memory after every frame and its
// memory cards' files each time they change, from a core that says where it keeps them, as the PlayStation 2's does with
// the tools' patch (held.h).
//
// The environment's DP_DRAWS, when it's set, names a file for each frame's draw list, from a core that keeps one, as the
// PlayStation 2's does with the tools' patch (play.patch): a hash of everything the console gave its graphics chip that
// frame, and how many things that was, 32 bits each. That's what a 3D game is proven by (docs/STANDARD.md).
//
// A core that draws with OpenGL, as the PlayStation 2's does, gets a graphics context with no window: on Linux from EGL,
// on Mesa's llvmpipe, which draws on the processor, so a picture doesn't depend on the computer's graphics card, and on
// a Mac from CGL, on Apple's software renderer, which does the same there, and on Windows from WGL, with a window nobody
// sees, on the Mesa the environment's DP_OPENGL names the folder of, which the tools fetch (build.mjs), so it's
// llvmpipe there too. It stops with a sentence on a computer that can't give one. The environment's DP_ANY_GRAPHICS lets it
// draw on whatever the computer has instead, its graphics card where it has one: for the check that shows why a proof
// mustn't (tools/test/ps2-3d.mjs), and for a game's capture, a picture for its card that proves nothing and that a
// person plays live, which the processor draws several times too slowly (tools/capture.mjs). The JSON
// on stderr says what drew, under "drawnBy".
//
// `call` runs one function of the console's program at a time, on a core that can, for the function check: on the
// GameCube's Dolphin as calls.h says, and on any other core as `call` below says.
//
// The environment's DP_LEAVE, when it's set, has the program end the moment its work is written, without the core's own
// ending, for a core whose ending can fail or never come, as Dolphin's does on Windows: nothing of a run is kept past
// it anyway.
//
// What goes to stdout goes whole, as `hand` below says. The environment's DP_REFUSED, only for the tests, has it treat
// every so many of its writes as turned away, to show that what the tools read is the same (tools/test/real-nds.mjs).

#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#define dlopen(path, flags) LoadLibraryA(path)
#define dlsym(lib, name) ((void*) GetProcAddress((HMODULE) (lib), name))
#define dup _dup
#define dup2 _dup2
#define NULL_FILE "NUL"
#else
#include <dlfcn.h>
#include <unistd.h>
#define NULL_FILE "/dev/null"
#endif

#include "explore.h"

// what's used of libretro's interface (libretro.h, MIT licence), which every core keeps the same
#define ENV_GET_CAN_DUPE 3
#define ENV_SHUTDOWN 7
#define ENV_GET_SYSTEM_DIRECTORY 9
#define ENV_SET_PIXEL_FORMAT 10
#define ENV_SET_HW_RENDER 14
#define ENV_GET_VARIABLE 15
#define ENV_SET_VARIABLES 16
#define ENV_GET_VARIABLE_UPDATE 17
#define ENV_GET_LOG_INTERFACE 27
#define ENV_GET_SAVE_DIRECTORY 31
#define ENV_SET_SYSTEM_AV_INFO 32
#define ENV_SET_GEOMETRY 37
#define ENV_GET_INPUT_BITMASKS 51
#define ENV_GET_CORE_OPTIONS_VERSION 52
#define DEVICE_JOYPAD 1
#define DEVICE_ANALOG 5
#define DEVICE_POINTER 6
#define JOYPAD_MASK 256
#define MEMORY_SYSTEM_RAM 2
#define HW_FRAME ((const void*) -1)

#define CONTEXT_OPENGL 1
#define CONTEXT_OPENGLES2 2
#define CONTEXT_OPENGL_CORE 3
#define CONTEXT_OPENGLES3 4
#define CONTEXT_OPENGLES_VERSION 5

struct game_info { const char* path; const void* data; size_t size; const char* meta; };
struct hw_render {
	int contextType;
	void (*contextReset)(void);
	uintptr_t (*currentFramebuffer)(void);
	void* (*procAddress)(const char*);
	bool depth, stencil, bottomLeftOrigin;
	unsigned major, minor;
	bool cacheContext;
	void (*contextDestroy)(void);
	bool debugContext;
};
struct system_info { const char* name; const char* version; const char* extensions; bool needsPath; bool blockExtract; };
struct av_info { unsigned baseWidth, baseHeight, maxWidth, maxHeight; float aspect; double fps, sampleRate; };
struct variable { const char* key; const char* value; };
struct log_callback { void (*log)(int level, const char* format, ...); };

typedef bool (*environment_t)(unsigned, void*);
static void (*retro_init)(void);
static void (*retro_get_system_info)(struct system_info*);
static void (*retro_get_system_av_info)(struct av_info*);
static void (*retro_set_environment)(environment_t);
static void (*retro_set_video_refresh)(void (*)(const void*, unsigned, unsigned, size_t));
static void (*retro_set_audio_sample)(void (*)(int16_t, int16_t));
static void (*retro_set_audio_sample_batch)(size_t (*)(const int16_t*, size_t));
static void (*retro_set_input_poll)(void (*)(void));
static void (*retro_set_input_state)(int16_t (*)(unsigned, unsigned, unsigned, unsigned));
static void (*retro_set_controller_port_device)(unsigned, unsigned);
static bool (*retro_load_game)(const struct game_info*);
static void (*retro_run)(void);
static void* (*retro_get_memory_data)(unsigned);
static size_t (*retro_get_memory_size)(unsigned);
static size_t (*retro_serialize_size)(void);
static bool (*retro_serialize)(void*, size_t);
static bool (*retro_unserialize)(const void*, size_t);

static FILE* out;
static FILE* err;

// Ends the program at once, with what it said written, without what a core does as a program ends: PPSSPP's threads are
// still running then, and what it tidies away under them stopped the program with an error. Windows runs a library's
// tidying even as a program ends at once, so there the program is stopped from outside, by itself.
static void endNow(int code) {
	fflush(NULL);
#ifdef _WIN32
	TerminateProcess(GetCurrentProcess(), (UINT) code);
#endif
	_Exit(code);
}

// What the tools are handed on stdout, written whole, a piece of at most 64 KB at a time. A piece the system turns away
// goes again once it takes it: on Windows a write to a pipe can be turned away while the tools are slow to read it, and
// the C library then drops what it was writing and goes on, which left the tools a stream with part of a picture
// missing, and frames read from the middle of one (#2097). Turned away for over a minute, or by tools that have
// stopped reading, it stops with a sentence, and the tools say the original didn't run.
static int handedTo = -1;
static unsigned char handing[1 << 16];
static size_t handingUsed;
static unsigned long refusedEvery, tries;

static void handOver(const unsigned char* at, size_t size) {
	for (unsigned waits = 0; size;) {
		size_t piece = size < sizeof handing ? size : sizeof handing;
		size_t done = 0;
		bool gone = false;
		if (!refusedEvery || ++tries % refusedEvery) {
#ifdef _WIN32
			DWORD wrote = 0;
			if (!WriteFile((HANDLE) _get_osfhandle(handedTo), at, (DWORD) piece, &wrote, NULL)) {
				DWORD why = GetLastError();
				gone = why == ERROR_BROKEN_PIPE || why == ERROR_NO_DATA;
			}
			done = wrote;
#else
			ssize_t wrote = write(handedTo, at, piece);
			if (wrote < 0 && errno == EINTR) continue;
			gone = wrote < 0 && errno == EPIPE;
			done = wrote > 0 ? (size_t) wrote : 0;
#endif
		}
		if (done) {
			at += done;
			size -= done;
			waits = 0;
			continue;
		}
		if (gone || waits == 6000) {
			fprintf(err, "The original's emulator couldn't hand its work over to the tools: %s.\n", gone ? "they had stopped reading it" : "the system turned it away for over a minute");
			endNow(2);
		}
		waits++;
#ifdef _WIN32
		Sleep(10);
#else
		nanosleep(&(struct timespec) { 0, 10000000 }, NULL);
#endif
	}
}

/** Hands the tools `count` things of `size` bytes, as fwrite would. */
static void hand(const void* bytes, size_t size, size_t count) {
	size_t total = size * count;
	if (!total) return;
	if (handingUsed + total > sizeof handing) {
		handOver(handing, handingUsed);
		handingUsed = 0;
	}
	if (total >= sizeof handing) {
		handOver(bytes, total);
		return;
	}
	memcpy(handing + handingUsed, bytes, total);
	handingUsed += total;
}

/** Hands over what's waiting, as fflush would. */
static void handNow(void) {
	handOver(handing, handingUsed);
	handingUsed = 0;
}

static int format = 0;   // 0RGB1555, as a core has until it asks for another
static uint32_t held;
static uint16_t* screen;
static unsigned screenW, screenH, wantedW, wantedH;
static int16_t* samples;
static size_t sampleCount, sampleRoom;
static uint16_t* picture;
static const char** settings;
static int settingCount;
static struct variable* variables;
static size_t variableCount;
static const char* systemFolder;
static const char* saveFolder;
static bool needsGraphics;
static struct hw_render* graphics;   // the core's, once it has asked for a graphics context the tools can give
static struct av_info av;   // what the core runs at, the last it said
static double wantedRate, soundAt;   // the rate the tools hear at, or 0 for the core's own, and how far between two samples
static int16_t soundBefore[2];
static uint32_t* sizes;   // each size the picture had: the frame it started at, its width and its height
static size_t sizeCount, sizeRoom;

#include "ran.h"
#include "ran-ps2.h"
#include "held.h"
#include "starts.h"
#include "calls.h"

static void* readAll(const char* path, size_t* size) {
	*size = 0;
	FILE* file = fopen(path, "rb");
	if (!file) return NULL;
	fseek(file, 0, SEEK_END);
	long length = ftell(file);
	fseek(file, 0, SEEK_SET);
	void* bytes = malloc(length ? length : 1);
	if (fread(bytes, 1, length, file) != (size_t) length) exit(1);
	fclose(file);
	*size = length;
	return bytes;
}

// The graphics context: what's used of EGL and OpenGL (Khronos's headers, MIT licence), found when a core asks for one, so
// the host needs neither to build, and a framebuffer of the largest picture the core says it shows, which it draws into.
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#define EGL_SURFACE_TYPE 0x3033
#define EGL_PBUFFER_BIT 0x0001
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES3_BIT 0x0040
#define EGL_OPENGL_BIT 0x0008
#define EGL_NONE 0x3038
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_OPENGL_API 0x30A2
#define EGL_CONTEXT_MAJOR_VERSION 0x3098
#define EGL_CONTEXT_MINOR_VERSION 0x30FB
#define EGL_CONTEXT_OPENGL_PROFILE_MASK 0x30FD
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_RENDERBUFFER 0x8D41
#define GL_RGBA8 0x8058
#define GL_DEPTH24_STENCIL8 0x88F0
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_RENDERER 0x1F01
#define GL_PACK_ALIGNMENT 0x0D05

// what finds an OpenGL function by its name on this computer: EGL's on Linux, the OpenGL framework itself on a Mac, and
// on Windows WGL's, or the OpenGL library's own for the few it has had since OpenGL 1.1
static void* (*glFunction)(const char*);
static unsigned framebuffer;
static char drawnBy[128];   // the renderer's own name for itself
static uint8_t* readBack;

static uintptr_t currentFramebuffer(void) {
	return framebuffer;
}

static void* procAddress(const char* name) {
	return glFunction(name);
}

#if defined(__APPLE__)
// A Mac's: Apple's OpenGL, a core profile with no window, from CGL, found when it's wanted so the host builds with a
// compiler alone. It asks for Apple's software renderer, which draws on the processor, so a picture is the same on
// every Mac whatever its graphics chip, as llvmpipe's is on Linux. Apple's and Mesa's still draw some things
// differently, which a game proven by draw lists, as a PlayStation 2 game is, doesn't depend on (docs/CONSOLES.md).
#define CGL_PFA_OPENGL_PROFILE 99
#define CGL_OPENGL_CORE_3_2 0x3200
#define CGL_PFA_COLOR_SIZE 8
#define CGL_PFA_ALPHA_SIZE 11
#define CGL_PFA_DEPTH_SIZE 12
#define CGL_PFA_STENCIL_SIZE 13
#define CGL_PFA_RENDERER_ID 70
#define CGL_RENDERER_SOFTWARE 0x00020400
static void* openGl;
static void* glContext;
static int (*cglMakeCurrent)(void*);
static void contextOnThread(bool here) {
	cglMakeCurrent(here ? glContext : NULL);
}
static void* frameworkFunction(const char* name) {
	return dlsym(openGl, name);
}
static const char* makeContext(bool any) {
	if (graphics->contextType != CONTEXT_OPENGL_CORE && graphics->contextType != CONTEXT_OPENGL) return "of OpenGL ES, which a Mac has none of";
	openGl = dlopen("/System/Library/Frameworks/OpenGL.framework/OpenGL", RTLD_NOW | RTLD_LOCAL);
	if (!openGl) return "which needs Apple's OpenGL, and this Mac's wouldn't load";
	int (*choose)(const int*, void**, int*) = dlsym(openGl, "CGLChoosePixelFormat");
	int (*create)(void*, void*, void**) = dlsym(openGl, "CGLCreateContext");
	int (*makeCurrent)(void*) = dlsym(openGl, "CGLSetCurrentContext");
	if (!choose || !create || !makeCurrent) return "which needs CGL, and this Mac's OpenGL has none";
	// with DP_ANY_GRAPHICS, the renderer the Mac would choose, on its graphics chip
	const int wanted[] = { CGL_PFA_OPENGL_PROFILE, CGL_OPENGL_CORE_3_2, CGL_PFA_COLOR_SIZE, 24, CGL_PFA_ALPHA_SIZE, 8, CGL_PFA_DEPTH_SIZE, 24, CGL_PFA_STENCIL_SIZE, 8, any ? 0 : CGL_PFA_RENDERER_ID, CGL_RENDERER_SOFTWARE, 0 };
	void* format = NULL;
	void* context = NULL;
	int count = 0;
	if (choose(wanted, &format, &count) || !format) return "of a kind this Mac's OpenGL can't make";
	if (create(format, NULL, &context) || !context || makeCurrent(context)) return "and this Mac's OpenGL wouldn't make one";
	glContext = context;
	cglMakeCurrent = makeCurrent;
	glFunction = frameworkFunction;
	return NULL;
}
#elif !defined(_WIN32)
// Linux's: EGL with no window, on Mesa's llvmpipe, which draws on the processor, whatever graphics card the computer
// has, so every computer draws the same
static void* glContext;
static void* eglDisplay;
static unsigned (*eglMakeCurrent)(void*, void*, void*, void*);
static void contextOnThread(bool here) {
	eglMakeCurrent(eglDisplay, NULL, NULL, here ? glContext : NULL);
}
static const char* makeContext(bool any) {
	if (!any) {
		setenv("LIBGL_ALWAYS_SOFTWARE", "1", 1);
		setenv("GALLIUM_DRIVER", "llvmpipe", 1);
	}
	setenv("MESA_SHADER_CACHE_DISABLE", "true", 1);
	void* egl = dlopen("libEGL.so.1", RTLD_NOW | RTLD_LOCAL);
	if (!egl) return "which needs EGL, from Mesa, and this computer has none";
	glFunction = (void* (*)(const char*)) dlsym(egl, "eglGetProcAddress");
	void* (*getPlatformDisplay)(unsigned, void*, const intptr_t*) = glFunction("eglGetPlatformDisplay");
	unsigned (*initialize)(void*, int*, int*) = glFunction("eglInitialize");
	unsigned (*bindApi)(unsigned) = glFunction("eglBindAPI");
	unsigned (*chooseConfig)(void*, const int*, void**, int, int*) = glFunction("eglChooseConfig");
	void* (*createContext)(void*, void*, void*, const int*) = glFunction("eglCreateContext");
	unsigned (*makeCurrent)(void*, void*, void*, void*) = glFunction("eglMakeCurrent");
	if (!getPlatformDisplay || !initialize || !bindApi || !chooseConfig || !createContext || !makeCurrent) return "which needs EGL 1.5, and this computer's is older";
	void* display = getPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, NULL, NULL);
	int major, minor, count;
	if (!display || !initialize(display, &major, &minor)) return "which needs Mesa's EGL with no window, and this computer's wouldn't start";
	bool es = graphics->contextType == CONTEXT_OPENGLES2 || graphics->contextType == CONTEXT_OPENGLES3 || graphics->contextType == CONTEXT_OPENGLES_VERSION;
	bindApi(es ? EGL_OPENGL_ES_API : EGL_OPENGL_API);
	// with no window, a config for off-screen surfaces, though it draws into its own framebuffer
	const int wanted[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, es ? EGL_OPENGL_ES3_BIT : EGL_OPENGL_BIT, EGL_NONE };
	void* config;
	if (!chooseConfig(display, wanted, &config, 1, &count) || !count) return "which this computer's EGL has none of";
	unsigned askedMajor = graphics->major ? graphics->major : graphics->contextType == CONTEXT_OPENGLES2 ? 2 : 3;
	// a core profile only when asked for, as OpenGL ES has no profiles
	int version[] = { EGL_CONTEXT_MAJOR_VERSION, askedMajor, EGL_CONTEXT_MINOR_VERSION, graphics->minor, EGL_NONE, 1, EGL_NONE };
	if (graphics->contextType == CONTEXT_OPENGL_CORE) version[4] = EGL_CONTEXT_OPENGL_PROFILE_MASK;
	void* context = createContext(display, config, NULL, version);
	if (!context || !makeCurrent(display, NULL, NULL, context)) return "of a version this computer's EGL can't make";
	glContext = context;
	eglDisplay = display;
	eglMakeCurrent = makeCurrent;
	return NULL;
}
#else
// Windows': WGL, on Mesa's llvmpipe, as on Linux. Windows' own OpenGL draws on the graphics card, or stops at OpenGL 1.1
// without one, so the tools fetch Mesa's build for Windows and name its folder in DP_OPENGL. It's loaded before the
// emulator is, which asks Windows for opengl32.dll by its name and is then given the one already here. A context needs
// a window's device on Windows, so it gets one nobody sees, and draws into its own framebuffer as everywhere else.
#define WGL_CONTEXT_MAJOR_VERSION 0x2091
#define WGL_CONTEXT_MINOR_VERSION 0x2092
#define WGL_CONTEXT_PROFILE_MASK 0x9126
#define WGL_CONTEXT_CORE_PROFILE_BIT 0x0001
#define WGL_CONTEXT_ES2_PROFILE_BIT 0x0004
static void* glContext;
static HMODULE openGl;
static HDC glDevice;
static BOOL (WINAPI* wglCurrent)(HDC, HGLRC);
static PROC (WINAPI* wglFunction)(const char*);
static void contextOnThread(bool here) {
	wglCurrent(here ? glDevice : NULL, here ? (HGLRC) glContext : NULL);
}
static void* libraryFunction(const char* name) {
	void* found = (void*) wglFunction(name);
	// some drivers answer a small number for a function they don't have
	if ((uintptr_t) found <= 3 || found == (void*) -1) found = (void*) GetProcAddress(openGl, name);
	return found;
}
// Mesa's OpenGL, from the folder the tools name, before the emulator loads: nothing when they name none, or when the
// check of why it mustn't asks for whatever the computer has
static void loadOpenGl(void) {
	const char* folder = getenv("DP_OPENGL");
	if (!folder || getenv("DP_ANY_GRAPHICS")) return;
	char path[1024];
	if (snprintf(path, sizeof path, "%s\\opengl32.dll", folder) >= (int) sizeof path) return;
	SetEnvironmentVariableA("GALLIUM_DRIVER", "llvmpipe");
	SetEnvironmentVariableA("MESA_SHADER_CACHE_DISABLE", "true");
	// its own folder is where it finds the rest of itself
	openGl = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
}
static const char* makeContext(bool any) {
	if (!openGl && !any) return "which needs Mesa's OpenGL on Windows, and it isn't where the tools keep it: npm run dp -- setup gets it again";
	// Windows' own OpenGL, the graphics card's, is given a window's pixel format through GDI, which is what finds the
	// card's driver: asked itself, as Mesa's is, it makes no context at all
	HMODULE gdi = openGl ? NULL : LoadLibraryA("gdi32.dll");
	if (!openGl) openGl = LoadLibraryA("opengl32.dll");
	if (!openGl) return "which needs OpenGL, and this computer's wouldn't load";
	int (WINAPI* choose)(HDC, const PIXELFORMATDESCRIPTOR*) = (void*) GetProcAddress(gdi ? gdi : openGl, gdi ? "ChoosePixelFormat" : "wglChoosePixelFormat");
	BOOL (WINAPI* setFormat)(HDC, int, const PIXELFORMATDESCRIPTOR*) = (void*) GetProcAddress(gdi ? gdi : openGl, gdi ? "SetPixelFormat" : "wglSetPixelFormat");
	HGLRC (WINAPI* create)(HDC) = (void*) GetProcAddress(openGl, "wglCreateContext");
	BOOL (WINAPI* destroy)(HGLRC) = (void*) GetProcAddress(openGl, "wglDeleteContext");
	wglCurrent = (void*) GetProcAddress(openGl, "wglMakeCurrent");
	wglFunction = (void*) GetProcAddress(openGl, "wglGetProcAddress");
	if (!choose || !setFormat || !create || !destroy || !wglCurrent || !wglFunction) return "which needs WGL, and this computer's OpenGL has none";
	HWND window = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 16, 16, NULL, NULL, GetModuleHandleA(NULL), NULL);
	glDevice = window ? GetDC(window) : NULL;
	if (!glDevice) return "which needs a window nobody sees, and Windows wouldn't make one";
	PIXELFORMATDESCRIPTOR wanted = { .nSize = sizeof wanted, .nVersion = 1, .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, .iPixelType = PFD_TYPE_RGBA, .cColorBits = 32, .cAlphaBits = 8, .cDepthBits = 24, .cStencilBits = 8 };
	int format = choose(glDevice, &wanted);
	if (!format || !setFormat(glDevice, format, &wanted)) return "of a kind this computer's OpenGL can't make";
	// the context of the version asked comes from a function only a context can give, so a first one, then the one kept
	HGLRC first = create(glDevice);
	if (!first || !wglCurrent(glDevice, first)) return "and this computer's OpenGL wouldn't make one";
	HGLRC (WINAPI* createWith)(HDC, HGLRC, const int*) = (void*) wglFunction("wglCreateContextAttribsARB");
	if (!createWith) return "which needs a context of a version it can ask for, and this computer's OpenGL only makes its oldest";
	bool es = graphics->contextType == CONTEXT_OPENGLES2 || graphics->contextType == CONTEXT_OPENGLES3 || graphics->contextType == CONTEXT_OPENGLES_VERSION;
	unsigned askedMajor = graphics->major ? graphics->major : graphics->contextType == CONTEXT_OPENGLES2 ? 2 : 3;
	// a profile only when one is asked for: OpenGL ES's, or the core one
	int version[] = { WGL_CONTEXT_MAJOR_VERSION, askedMajor, WGL_CONTEXT_MINOR_VERSION, graphics->minor, 0, 0, 0 };
	if (es || graphics->contextType == CONTEXT_OPENGL_CORE) {
		version[4] = WGL_CONTEXT_PROFILE_MASK;
		version[5] = es ? WGL_CONTEXT_ES2_PROFILE_BIT : WGL_CONTEXT_CORE_PROFILE_BIT;
	}
	HGLRC context = createWith(glDevice, NULL, version);
	wglCurrent(NULL, NULL);
	destroy(first);
	if (!context || !wglCurrent(glDevice, context)) return "of a version this computer's OpenGL can't make";
	glContext = context;
	glFunction = libraryFunction;
	return NULL;
}
#endif

// why there's no context, or NULL once there is one, current on this thread, with the core's framebuffer bound
static const char* makeGraphics(unsigned width, unsigned height) {
	bool any = getenv("DP_ANY_GRAPHICS") != NULL;
	const char* why = makeContext(any);
	if (why) return why;
	const char* (*getString)(unsigned) = glFunction("glGetString");
	const char* renderer = getString(GL_RENDERER);
	// what drew it, with nothing in it that would end the JSON it's said in
	for (size_t i = 0; renderer && renderer[i] && i < sizeof drawnBy - 1; i++) drawnBy[i] = renderer[i] == '"' || renderer[i] == '\\' ? '\'' : renderer[i];
#ifdef __APPLE__
	if (!any && (!renderer || !strstr(renderer, "Software"))) return "and this Mac's draws on its graphics chip, not with Apple's software renderer, so its pictures could differ from every other Mac's";
#else
	if (!any && (!renderer || !strstr(renderer, "llvmpipe"))) return "and this computer's draws on its graphics card, not with Mesa's llvmpipe, so its pictures could differ from everyone else's";
#endif
	void (*genFramebuffers)(int, unsigned*) = glFunction("glGenFramebuffers");
	void (*bindFramebuffer)(unsigned, unsigned) = glFunction("glBindFramebuffer");
	void (*genRenderbuffers)(int, unsigned*) = glFunction("glGenRenderbuffers");
	void (*bindRenderbuffer)(unsigned, unsigned) = glFunction("glBindRenderbuffer");
	void (*renderbufferStorage)(unsigned, unsigned, int, int) = glFunction("glRenderbufferStorage");
	void (*framebufferRenderbuffer)(unsigned, unsigned, unsigned, unsigned) = glFunction("glFramebufferRenderbuffer");
	unsigned (*checkFramebuffer)(unsigned) = glFunction("glCheckFramebufferStatus");
	if (!genFramebuffers || !bindFramebuffer || !genRenderbuffers || !bindRenderbuffer || !renderbufferStorage || !framebufferRenderbuffer || !checkFramebuffer) return "without the framebuffer functions it needs";
	unsigned buffers[2];
	genFramebuffers(1, &framebuffer);
	bindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	genRenderbuffers(2, buffers);
	bindRenderbuffer(GL_RENDERBUFFER, buffers[0]);
	renderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, width, height);
	framebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, buffers[0]);
	if (graphics->depth || graphics->stencil) {
		bindRenderbuffer(GL_RENDERBUFFER, buffers[1]);
		renderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
		framebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, buffers[1]);
	}
	if (checkFramebuffer(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return "and its framebuffer wouldn't be made";
	readBack = malloc((size_t) width * height * 4);
	return NULL;
}

// the picture the core drew into the framebuffer, read back, as one it had handed over: 32-bit, its top line first
static const void* drawnPicture(unsigned width, unsigned height, size_t* pitch) {
	static void (*bindFramebuffer)(unsigned, unsigned), (*pixelStore)(unsigned, int), (*readPixels)(int, int, int, int, unsigned, unsigned, void*);
	if (!readPixels) {
		bindFramebuffer = glFunction("glBindFramebuffer");
		pixelStore = glFunction("glPixelStorei");
		readPixels = glFunction("glReadPixels");
	}
	bindFramebuffer(GL_READ_FRAMEBUFFER, framebuffer);
	pixelStore(GL_PACK_ALIGNMENT, 1);
	readPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, readBack);
	// in OpenGL's order, red first in memory and the bottom line first unless the core drew it upside down
	uint32_t* rows = (uint32_t*) readBack;
	if (graphics->bottomLeftOrigin) {
		for (unsigned y = 0; y < height / 2; y++) {
			uint32_t* top = rows + y * width;
			uint32_t* bottom = rows + (height - 1 - y) * width;
			for (unsigned x = 0; x < width; x++) {
				uint32_t kept = top[x];
				top[x] = bottom[x];
				bottom[x] = kept;
			}
		}
	}
	for (size_t p = 0; p < (size_t) width * height; p++) {
		const uint8_t* bytes = readBack + p * 4;
		rows[p] = (uint32_t) bytes[0] << 16 | bytes[1] << 8 | bytes[2];
	}
	*pitch = width * 4;
	return readBack;
}

// what the core prints goes nowhere, unless the environment's DP_SAYS is set, for finding out why a core won't run a copy
static void quiet(int level, const char* text, ...) {
	(void) level;
	if (!getenv("DP_SAYS")) return;
	va_list args;
	va_start(args, text);
	vfprintf(err, text, args);
	va_end(args);
}

static bool environment(unsigned command, void* data) {
	switch (command & 0xFFFF) {
	case ENV_GET_CAN_DUPE: *(bool*) data = true; return true;
	case ENV_GET_SYSTEM_DIRECTORY: *(const char**) data = systemFolder; return true;
	case ENV_GET_SAVE_DIRECTORY: *(const char**) data = saveFolder; return true;
	case ENV_SET_PIXEL_FORMAT: format = *(int*) data; return true;
	case ENV_GET_LOG_INTERFACE: ((struct log_callback*) data)->log = quiet; return true;
	case ENV_GET_VARIABLE_UPDATE: *(bool*) data = false; return true;
	case ENV_GET_INPUT_BITMASKS: return true;
	case ENV_GET_CORE_OPTIONS_VERSION: *(unsigned*) data = 0; return true;
	case ENV_SET_VARIABLES: {
		const struct variable* list = data;
		variableCount = 0;
		while (list[variableCount].key) variableCount++;
		variables = malloc(sizeof(struct variable) * (variableCount + 1));
		for (size_t i = 0; i < variableCount; i++) {
			// "What it does; first|second": the first is its default
			const char* choices = strchr(list[i].value, ';');
			choices = choices ? choices + 1 : list[i].value;
			while (*choices == ' ') choices++;
			const char* end = strchr(choices, '|');
			size_t length = end ? (size_t) (end - choices) : strlen(choices);
			char* first = malloc(length + 1);
			memcpy(first, choices, length);
			first[length] = 0;
			variables[i].key = list[i].key;
			variables[i].value = first;
		}
		return true;
	}
	case ENV_GET_VARIABLE: {
		struct variable* wanted = data;
		wanted->value = NULL;
		size_t length = strlen(wanted->key);
		for (int i = 0; i < settingCount; i++) {
			if (!strncmp(settings[i], wanted->key, length) && settings[i][length] == '=') {
				wanted->value = settings[i] + length + 1;
				return true;
			}
		}
		for (size_t i = 0; i < variableCount; i++) {
			if (!strcmp(variables[i].key, wanted->key)) {
				wanted->value = variables[i].value;
				return true;
			}
		}
		return false;
	}
	case ENV_SET_HW_RENDER: {
		// OpenGL of any kind, which the tools make once the game has loaded. Anything else, such as Vulkan, they can't give
		needsGraphics = true;
		struct hw_render* asked = data;
		if (asked->contextType < CONTEXT_OPENGL || asked->contextType > CONTEXT_OPENGLES_VERSION) return false;
		asked->currentFramebuffer = currentFramebuffer;
		asked->procAddress = procAddress;
		graphics = asked;
		return true;
	}
	case ENV_SET_SYSTEM_AV_INFO: av = *(struct av_info*) data; return true;
	case ENV_SET_GEOMETRY: return true;
	default: return false;
	}
}

// the frame in 15-bit colour, red in its low bits, as the browser's pixels reduce to
static void videoRefresh(const void* data, unsigned width, unsigned height, size_t pitch) {
	int pixels = format;
	if (data == HW_FRAME && graphics) {
		data = drawnPicture(width, height, &pitch);
		pixels = 1;
	}
	if (!data || data == HW_FRAME) return;
	if (width * height > screenW * screenH || !screen) screen = realloc(screen, width * height * 2);
	screenW = width;
	screenH = height;
	for (unsigned y = 0; y < height; y++) {
		const uint8_t* row = (const uint8_t*) data + y * pitch;
		uint16_t* to = screen + y * width;
		if (pixels == 1) {
			const uint32_t* from = (const uint32_t*) row;
			for (unsigned x = 0; x < width; x++) to[x] = (from[x] >> 19 & 31) | (from[x] >> 11 & 31) << 5 | (from[x] >> 3 & 31) << 10;
		} else if (pixels == 2) {
			const uint16_t* from = (const uint16_t*) row;
			for (unsigned x = 0; x < width; x++) to[x] = (from[x] >> 11 & 31) | (from[x] >> 6 & 31) << 5 | (from[x] & 31) << 10;
		} else {
			const uint16_t* from = (const uint16_t*) row;
			for (unsigned x = 0; x < width; x++) to[x] = (from[x] >> 10 & 31) | (from[x] >> 5 & 31) << 5 | (from[x] & 31) << 10;
		}
	}
}

static int16_t* exactSamples;
static size_t exactRoom;
static void keepSamples(const int16_t* data, size_t frames) {
	if (sampleCount + frames * 2 > sampleRoom) {
		sampleRoom = (sampleCount + frames * 2) * 2;
		samples = realloc(samples, sampleRoom * 2);
		if (exactRoom) exactSamples = realloc(exactSamples, (exactRoom = sampleRoom) * 2);
	}
	// 10-bit units, 512 being as loud as the mix goes, so that "quieter than one step" means the same on every console
	for (size_t i = 0; i < frames * 2; i++) samples[sampleCount + i] = data[i] >> 6;
	// and the core's own 16 bits, for a game whose samples the tools compare exactly, as a PlayStation 2's (DP_SOUND_EXACT)
	if (exactRoom) memcpy(exactSamples + sampleCount, data, frames * 4);
	sampleCount += frames * 2;
}

static size_t audioBatch(const int16_t* data, size_t frames) {
	if (!wantedRate || av.sampleRate == wantedRate) {
		keepSamples(data, frames);
	} else {
		// at the rate the tools hear at, on a straight line between each two of the core's samples
		double step = av.sampleRate / wantedRate;
		for (size_t i = 0; i < frames; i++) {
			const int16_t* now = data + i * 2;
			for (; soundAt < 1; soundAt += step) {
				int16_t pair[2] = { soundBefore[0] + (now[0] - soundBefore[0]) * soundAt, soundBefore[1] + (now[1] - soundBefore[1]) * soundAt };
				keepSamples(pair, 1);
			}
			soundAt -= 1;
			memcpy(soundBefore, now, sizeof soundBefore);
		}
	}
	return frames;
}

static void audioSample(int16_t left, int16_t right) {
	int16_t pair[2] = { left, right };
	audioBatch(pair, 1);
}

static void inputPoll(void) {}

static const uint32_t* (*coreRan)(uint32_t*);   // which functions ran in the frame, from a core that says so itself
static bool touched;   // whether the console has a screen that's touched (DP_TOUCH)
static uint32_t memoryBase;   // where the console's work memory starts, from a core that says

static int16_t inputState(unsigned port, unsigned device, unsigned index, unsigned id) {
	if (port) return 0;
	if (touched) {
		// the touch, in the bits a console with sticks keeps their directions in: whether, across and down
		if (device == DEVICE_POINTER) return index ? 0 : id == 2 ? (held >> 15) & 1 : id == 0 ? (held >> 16) & 255 : id == 1 ? (held >> 24) & 255 : 0;
		if (device == DEVICE_JOYPAD) return id == JOYPAD_MASK ? held & 0x7FFF : id < 15 ? (held >> id) & 1 : 0;
		return 0;
	}
	if (device == DEVICE_JOYPAD) {
		if (id == JOYPAD_MASK) return held & 0xFFFF;
		return id < 16 ? (held >> id) & 1 : 0;
	}
	if (device == DEVICE_ANALOG && index < 2 && id < 2) {
		// the sticks' directions, all the way over: the bits after the 16 buttons, left, right, up, down for each stick
		uint32_t bits = held >> (16 + index * 4 + id * 2);
		return (bits & 2 ? 0x7FFF : 0) + (bits & 1 ? -0x7FFF : 0);
	}
	return 0;
}

static void hashOf(uint32_t* hash, uint32_t* plain) {
	*hash = 0x811C9DC5;
	uint32_t pixels = screenW * screenH;
	*plain = pixels ? screen[0] : 0xFFFFFFFF;
	for (uint32_t p = 0; p < pixels; p++) {
		*hash = (*hash ^ screen[p]) * 0x01000193;
		if (screen[p] != *plain) *plain = 0xFFFFFFFF;
	}
	// the same pixels in another shape are another picture
	*hash = (*hash ^ screenW) * 0x01000193;
	*hash = (*hash ^ screenH) * 0x01000193;
}

// keeps the picture's size if it has just changed
static void noteSize(long frame) {
	if (sizeCount && sizes[(sizeCount - 1) * 3 + 1] == screenW && sizes[(sizeCount - 1) * 3 + 2] == screenH) return;
	if (!sizeCount && !screenW) return;   // nothing shown yet
	if (sizeCount == sizeRoom) {
		sizeRoom = sizeRoom ? sizeRoom * 2 : 16;
		sizes = realloc(sizes, sizeRoom * 3 * 4);
	}
	sizes[sizeCount * 3] = frame;
	sizes[sizeCount * 3 + 1] = screenW;
	sizes[sizeCount * 3 + 2] = screenH;
	sizeCount++;
}

// the picture at the console's size, whatever size the core's is
static void writePicture(void) {
	for (unsigned y = 0; y < wantedH; y++) {
		for (unsigned x = 0; x < wantedW; x++) picture[y * wantedW + x] = x < screenW && y < screenH ? screen[y * screenW + x] : 0;
	}
	hand(picture, 2, wantedW * wantedH);
}

static void* find(void* library, const char* name) {
	void* found = dlsym(library, name);
	if (!found) {
		fprintf(err, "The core has no %s.\n", name);
		exit(2);
	}
	return found;
}

// what the search needs of the console (lib/explore.h): the one core this program runs
static size_t searchSize;
static int searchCounts;                    // whether it counts what hasn't been played (ran-ps2.h)
static uint64_t (*searchFrames)(void);      // how long the console has played, from a core that says
#define SEARCH_UNTOUCHED 0xFFFF0000u
#define SEARCH_FRAMES 0xFFFF0004u
static void searchFrame(void* console, uint32_t buttons) {
	(void) console;
	held = buttons;
	sampleCount = 0;
	ps2search.untouched = 0;
	retro_run();
}
static void searchSave(void* console, void* to) {
	(void) console;
	if (!retro_serialize(to, searchSize)) {
		fprintf(err, "The core wouldn't copy its state out.\n");
		exit(2);
	}
}
static void searchLoad(void* console, const void* from) {
	(void) console;
	if (!retro_unserialize(from, searchSize)) {
		fprintf(err, "The core wouldn't take its state back.\n");
		exit(2);
	}
}
static int searchRead(void* console, uint32_t address, uint32_t bytes, uint32_t* value) {
	(void) console;
	// the two values no console has: what happened in the last frame that hadn't been played, and how long it has played
	if (address == SEARCH_UNTOUCHED && searchCounts) {
		*value = ps2search.untouched;
		return 1;
	}
	if (address == SEARCH_FRAMES && searchFrames) {
		*value = (uint32_t) searchFrames();
		return 1;
	}
	uint8_t* memory = retro_get_memory_data(MEMORY_SYSTEM_RAM);
	address -= memoryBase;
	if (!memory || (size_t) address + bytes > retro_get_memory_size(MEMORY_SYSTEM_RAM)) return 0;
	*value = 0;
	for (uint32_t i = 0; i < bytes; i++) *value |= (uint32_t) memory[address + i] << (i * 8);
	return 1;
}
static void searchSet(void* console, uint32_t address, uint32_t bytes, uint32_t value) {
	(void) console;
	uint8_t* memory = retro_get_memory_data(MEMORY_SYSTEM_RAM);
	size_t size = retro_get_memory_size(MEMORY_SYSTEM_RAM);
	address -= memoryBase;
	for (uint32_t i = 0; i < bytes && memory && address + i < size; i++) memory[address + i] = value >> (i * 8);
}

// A graphics context is one thread's at a time, and the search plays the console on a thread of its own: the emulator's
// goes with it. Without it, what the emulator draws there goes nowhere on Linux, and on a Mac the search stopped (#1707)
static void searchThread(void* console, int plays) {
	(void) console;
	if (glContext) contextOnThread(plays);
}

// what a core that tells of each instruction it's about to run tells: which functions ran in the frame (ran.h), and
// what the console held as one started (starts.h), each only when it's asked for
static int pcWatched;
static void reachedPc(uint32_t pc) {
	ranReachedPc(pc);
	startsReached(pc);
}

// `call`: one function of the original at a time, for the function check of a console whose core can run one, as the
// PlayStation Portable's does with the tools' patch (ppsspp.patch, dreamports_call). The copy is started and played for
// one frame, so the console is there, and then the program is told what to do on stdin, in little-endian words, and
// answers on stdout, as tools/ps1/call.c does for the PlayStation:
//
//   first      it says how many bytes of work memory the console has.
//   'I' image  the memory every call starts from: how many places, then each place's address, how many bytes of the
//              image it is and how far its mirrors reach from it, then a mask every address is cut to first, then the
//              bytes of every place in turn. They're written into the console's memory. Answers 'k'.
//   'C' call   the function's address, how many bytes long it is, how many instructions it may run, where it comes back
//              to, the 32 registers with hi and lo, the floating-point unit's 32 and its control register, the vector
//              unit's 128 and its 16 control registers, the changes to the image, a count then each one's address, bytes
//              and value, and the places that stop a call, a count then each. Answers how it ended, where, the pc, how
//              many instructions ran and the registers it left, 215 words; a byte for each instruction of the function;
//              each place it read, the first time, a count then each's address, bytes and value; and each 256 bytes of
//              the image it wrote, a count then each's number and the bytes it left. Then the memory is as it was.
//   'Q'        ends it.
// what a call is given and what it leaves, in words: four of its own, the 32 registers, hi and lo, the floating-point
// unit's 32 registers and its control register, and the vector unit's 128 registers and its 16 control registers
#define CALL_HEAD 215
struct callPlace { uint32_t address, bytes, span, at; };
static struct callPlace callPlaces[16];
static uint32_t callPlaceCount, callMask, callImageBytes;
static uint8_t* callImage;
static const uint8_t* (*callMemory)(uint32_t, uint32_t, uint32_t);
static uint32_t* callReads;
static size_t callReadCount, callReadRoom;
static uint32_t callSeen[1 << 16];
static uint8_t* callWritten;
static uint32_t* callChunks;
static size_t callChunkCount;

// where an address is in the image, or -1
static long callAt(uint32_t address) {
	uint32_t cut = address & callMask;
	for (uint32_t i = 0; i < callPlaceCount; i++) {
		struct callPlace* p = &callPlaces[i];
		if (cut >= p->address && cut - p->address < p->span) return (long) (p->at + (cut - p->address) % p->bytes);
	}
	return -1;
}
// the console's address of a place in the image
static uint32_t callAddressOf(uint32_t at) {
	for (uint32_t i = 0; i < callPlaceCount; i++) if (at >= callPlaces[i].at && at < callPlaces[i].at + callPlaces[i].bytes) return callPlaces[i].address + at - callPlaces[i].at;
	return 0;
}
static void callCopy(uint32_t at, uint32_t bytes, const uint8_t* from) {
	uint8_t* to = (uint8_t*) callMemory(0, callAddressOf(at), bytes);
	if (to) memcpy(to, from, bytes);
}

static void callNoted(uint32_t address, uint32_t bytes, uint32_t how) {
	for (uint32_t done = 0; done < bytes; done += bytes > 4 ? 4 : bytes) {
		uint32_t place = address + done, size = bytes > 4 ? 4 : bytes;
		long at = callAt(place);
		if (at < 0) continue;
		if (how & 2) {
			for (long chunk = at >> 8; chunk <= (at + size - 1) >> 8; chunk++) {
				if (callWritten[chunk]) continue;
				callWritten[chunk] = 1;
				callChunks[callChunkCount++] = (uint32_t) chunk;
			}
		}
		if (!(how & 1)) continue;
		// the first read of each place, by a table of what was read in this call
		uint32_t slot = (place * 2654435761u) >> 16;
		while (callSeen[slot] && callSeen[slot] != place + 1) slot = (slot + 1) & 0xFFFF;
		if (callSeen[slot]) continue;
		if (callReadCount >= 0x8000) continue;
		callSeen[slot] = place + 1;
		const uint8_t* now = callMemory(0, place, size);
		uint32_t value = 0;
		for (uint32_t i = 0; now && i < size; i++) value |= (uint32_t) now[i] << (i * 8);
		if (callReadCount == callReadRoom) callReads = realloc(callReads, (callReadRoom = callReadRoom ? callReadRoom * 2 : 1024) * 12);
		callReads[callReadCount * 3] = place;
		callReads[callReadCount * 3 + 1] = size;
		callReads[callReadCount * 3 + 2] = value;
		callReadCount++;
	}
}

static bool callWords(uint32_t* words, size_t count) { return fread(words, 4, count, stdin) == count; }

static int serveCalls(void* library) {
	void (*call)(const uint32_t*, uint32_t*, uint8_t*, void (*)(uint32_t, uint32_t, uint32_t)) = dlsym(library, "dreamports_call");
	callMemory = dlsym(library, "dreamports_memory");
	if (!call || !callMemory) {
		fprintf(err, "The core can't run one function at a time: npm run dp -- setup builds it again, with the tools' change to it.\n");
		return 2;
	}
	uint32_t memorySize = (uint32_t) retro_get_memory_size(MEMORY_SYSTEM_RAM);
	hand(&memorySize, 4, 1);
	handNow();
	uint32_t* in = NULL;
	size_t inRoom = 0;
	for (;;) {
		int command = fgetc(stdin);
		if (command == EOF || command == 'Q') return 0;
		if (command == 'I') {
			uint32_t count;
			if (!callWords(&count, 1) || count > 16) return 2;
			callImageBytes = 0;
			for (uint32_t i = 0; i < count; i++) {
				uint32_t place[3];
				if (!callWords(place, 3)) return 2;
				callPlaces[i] = (struct callPlace) { place[0], place[1], place[2], callImageBytes };
				callImageBytes += place[1];
			}
			callPlaceCount = count;
			if (!callWords(&callMask, 1)) return 2;
			callImage = realloc(callImage, callImageBytes);
			callWritten = realloc(callWritten, (callImageBytes >> 8) + 1);
			callChunks = realloc(callChunks, ((callImageBytes >> 8) + 1) * 4);
			memset(callWritten, 0, (callImageBytes >> 8) + 1);
			if (fread(callImage, 1, callImageBytes, stdin) != callImageBytes) return 2;
			for (uint32_t i = 0; i < count; i++) callCopy(callPlaces[i].at, callPlaces[i].bytes, callImage + callPlaces[i].at);
			hand("k", 1, 1);
			handNow();
			continue;
		}
		if (command != 'C') {
			fprintf(err, "The function check asked for something it doesn't have: %d\n", command);
			return 2;
		}
		uint32_t head[CALL_HEAD], count;
		if (!callWords(head, CALL_HEAD) || !callWords(&count, 1)) return 2;
		uint32_t* changes = malloc((count ? count : 1) * 12);
		if (!callWords(changes, count * 3)) return 2;
		uint32_t stopCount;
		if (!callWords(&stopCount, 1)) return 2;
		if (CALL_HEAD + 1 + stopCount > inRoom) in = realloc(in, (inRoom = CALL_HEAD + 1 + stopCount) * 4);
		memcpy(in, head, CALL_HEAD * 4);
		in[CALL_HEAD] = stopCount;
		if (!callWords(in + CALL_HEAD + 1, stopCount)) return 2;
		for (uint32_t i = 0; i < count; i++) {
			uint8_t* to = (uint8_t*) callMemory(0, changes[i * 3], changes[i * 3 + 1]);
			for (uint32_t b = 0; to && b < changes[i * 3 + 1]; b++) to[b] = (uint8_t) (changes[i * 3 + 2] >> (b * 8));
		}
		uint32_t span = head[1], result[CALL_HEAD];
		uint8_t* ran = calloc(span / 4 + 1, 1);
		callReadCount = 0;
		callChunkCount = 0;
		memset(callSeen, 0, sizeof callSeen);
		call(in, result, ran, callNoted);
		hand(result, 4, CALL_HEAD);
		hand(ran, 1, span / 4);
		uint32_t reads = (uint32_t) callReadCount, chunks = (uint32_t) callChunkCount;
		hand(&reads, 4, 1);
		hand(callReads, 12, callReadCount);
		hand(&chunks, 4, 1);
		for (size_t i = 0; i < callChunkCount; i++) {
			uint32_t chunk = callChunks[i], at = chunk << 8;
			const uint8_t* now = callMemory(0, callAddressOf(at), 256);
			hand(&chunk, 4, 1);
			hand(now ? now : callImage + at, 1, 256);
			// and the memory as it was
			callCopy(at, 256, callImage + at);
			callWritten[chunk] = 0;
		}
		for (uint32_t i = 0; i < count; i++) {
			long at = callAt(changes[i * 3]);
			if (at >= 0) callCopy((uint32_t) at, changes[i * 3 + 1], callImage + at);
		}
		handNow();
		free(ran);
		free(changes);
	}
}

static int run(int argc, char** argv);

int main(int argc, char** argv) {
	int code = run(argc, argv);
	if (handedTo >= 0) handNow();
	if (getenv("DP_LEAVE")) {
		fflush(NULL);
#ifdef _WIN32
		TerminateProcess(GetCurrentProcess(), (UINT) code);
#else
		_exit(code);
#endif
	}
	return code;
}

static int run(int argc, char** argv) {
	bool live = argc >= 6 && !strcmp(argv[3], "live"), route = argc >= 5 && !strcmp(argv[3], "route"), calls = argc >= 4 && !strcmp(argv[3], "call");
	if (argc < (live ? 6 : route ? 5 : calls ? 4 : 12)) {
		fprintf(stderr, "Usage: host CORE ROM FRAMES BUTTONS FUNCTIONS PICTURES SOUND SETS - WIDTH HEIGHT [KEY=VALUE…]\n       host CORE ROM live WIDTH HEIGHT [KEY=VALUE…]\n       host CORE ROM route SPEC [KEY=VALUE…]\n       host CORE ROM call [KEY=VALUE…]\n");
		return 2;
	}
	// what the core prints goes nowhere: stdout is for the tools alone
	out = fdopen(dup(1), "wb");
	err = fdopen(dup(2), "w");
#ifdef _WIN32
	_setmode(_fileno(out), _O_BINARY);
	_setmode(_fileno(stdin), _O_BINARY);
#endif
	FILE* nothing = fopen(NULL_FILE, "w");
	dup2(fileno(nothing), 1);
	dup2(fileno(nothing), 2);
	// the route finder's search writes its buttons to `out` (explore.h); everything else is handed over whole (hand)
	static char outBuffer[1 << 16];
	setvbuf(out, outBuffer, _IOFBF, sizeof outBuffer);
	handedTo = fileno(out);
	refusedEvery = getenv("DP_REFUSED") ? strtoul(getenv("DP_REFUSED"), NULL, 10) : 0;

	// a search and a call show no picture, so they're given no size for one
	int at = live ? 4 : route ? 3 : calls ? 2 : 10;
	wantedW = route || calls ? 0 : atoi(argv[at]);
	wantedH = route || calls ? 0 : atoi(argv[at + 1]);
	settings = (const char**) argv + at + 2;
	settingCount = argc - at - 2;
	picture = malloc(wantedW * wantedH * 2 + 2);
	touched = getenv("DP_TOUCH") != NULL;
	systemFolder = getenv("DP_SYSTEM") ? getenv("DP_SYSTEM") : ".";
	saveFolder = getenv("DP_SAVE_FOLDER") ? getenv("DP_SAVE_FOLDER") : ".";

#ifdef _WIN32
	loadOpenGl();
#endif
	void* library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		fprintf(err, "The core wouldn't load.\n");
		return 2;
	}
	retro_init = find(library, "retro_init");
	retro_get_system_info = find(library, "retro_get_system_info");
	retro_get_system_av_info = find(library, "retro_get_system_av_info");
	retro_set_environment = find(library, "retro_set_environment");
	retro_set_video_refresh = find(library, "retro_set_video_refresh");
	retro_set_audio_sample = find(library, "retro_set_audio_sample");
	retro_set_audio_sample_batch = find(library, "retro_set_audio_sample_batch");
	retro_set_input_poll = find(library, "retro_set_input_poll");
	retro_set_input_state = find(library, "retro_set_input_state");
	retro_set_controller_port_device = find(library, "retro_set_controller_port_device");
	retro_load_game = find(library, "retro_load_game");
	retro_run = find(library, "retro_run");
	retro_get_memory_data = find(library, "retro_get_memory_data");
	retro_get_memory_size = find(library, "retro_get_memory_size");
	uint32_t (*baseOfMemory)(void) = dlsym(library, "dreamports_memory_base");
	if (baseOfMemory) memoryBase = baseOfMemory();
	if (route) {
		retro_serialize_size = find(library, "retro_serialize_size");
		retro_serialize = find(library, "retro_serialize");
		retro_unserialize = find(library, "retro_unserialize");
	}

	retro_set_environment(environment);
	retro_set_video_refresh(videoRefresh);
	retro_set_audio_sample(audioSample);
	retro_set_audio_sample_batch(audioBatch);
	retro_set_input_poll(inputPoll);
	retro_set_input_state(inputState);
	retro_init();

	// A capture asks an emulator the tools made exact to play its own quick way instead, which isn't the console's to the
	// last bit (tools/capture.mjs, play.patch): the environment's DP_QUICK, told before the game loads. Nothing that proves
	// anything sets it
	const char* quick = getenv("DP_QUICK");
	if (quick && !strcmp(quick, "1")) {
		void (*playQuick)(void) = dlsym(library, "dreamports_quick");
		if (playQuick) playQuick();
	}

	// what ran, from a core that tells of every instruction, only when something of it is asked for, told before the game
	// loads, as the PlayStation 2's core starts the console as it does
	if (!live && !route && !calls) {
		size_t functionsSize = 0;
		uint32_t* functions = strcmp(argv[5], "-") ? readAll(argv[5], &functionsSize) : NULL;
		ps2Watch watch = dlsym(library, "dreamports_watch");
		// a PlayStation Portable's, whose code map is of addresses in the console's memory for games, from 0x08800000
		void (*tellMips)(void (*)(uint32_t, uint32_t, uint32_t)) = dlsym(library, "retro_dreamports_ran_mips");
		if (tellMips) {
			ran.base = 0x08800000;
			ran.reach = 0x03800000;
		}
		// a core that says itself which of the functions ran in a frame, as the Nintendo DS's does, whose code is all in
		// memory, at addresses too far apart for a table of places: it's given them, and asked after each frame
		void (*coreFunctions)(const uint32_t*, size_t) = dlsym(library, "dreamports_functions");
		if (coreFunctions && functions) {
			coreFunctions(functions, functionsSize / 24);
			coreRan = dlsym(library, "dreamports_ran_in_frame");
		}
		// a core that tells only where the processor is about to run, as the PlayStation's does: its functions by their
		// places in the console's memory, whichever of its addresses a code map names them at
		void (*watchPc)(void (*)(uint32_t)) = dlsym(library, "dreamports_watch_pc");
		if (watchPc && !watch && !coreRan) for (size_t i = 0; i + 6 <= functionsSize / 4; i += 6) functions[i] = ranPlaystationPlace(functions[i]);
		if (coreRan) ranOpen(NULL, 0, 0);
		else if (ranOpen(functions, functionsSize / 4, !watch) || (watch && (getenv("DP_CONTENT") || getenv("DP_WHY") || getenv("DP_STARTS")))) {
			void (*tell)(void (*)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)) = dlsym(library, "retro_dreamports_ran");
			void (*tell65816)(void (*)(uint32_t, uint32_t, uint32_t, const uint32_t*)) = dlsym(library, "retro_dreamports_ran65816");
			void (*tellSm83)(void (*)(uint32_t, uint32_t, uint32_t, uint32_t)) = dlsym(library, "retro_dreamports_ran_sm83");
			void (*tellAt)(void (*)(uint32_t, uint32_t)) = dlsym(library, "retro_dreamports_ran_at");
			if (watch) ps2Open(watch, functions);
			else if (tellMips) tellMips(ranInstructionMips);
			else if (tell) tell(ranInstruction);
			else if (tell65816) tell65816(ranInstruction65816);
			else if (tellSm83) tellSm83(ranInstructionSm83);
			else if (tellAt) tellAt(ranAt);
			else if (watchPc) pcWatched |= 1;
			else {
				fprintf(err, "The core doesn't say which instructions it runs: npm run dp -- setup builds it again, with the tools' change to it.\n");
				return 2;
			}
		}
	}

	// a search for what hasn't been played, on a core that tells of what it runs, told before the game loads too
	if (route) {
		ps2Watch watch = dlsym(library, "dreamports_watch");
		searchCounts = watch && ps2SearchOpen(watch);
		searchFrames = dlsym(library, "dreamports_frames");
	}

	// the memory cards the game starts from, before it loads (held.h)
	if (!live && !route && !calls) heldStart(dlsym(library, "dreamports_memory_card"));

	struct system_info info = { 0 };
	retro_get_system_info(&info);
	struct game_info game = { .path = argv[2] };
	size_t size = 0;
	if (!info.needsPath) {
		game.data = readAll(argv[2], &size);
		game.size = size;
	}
	if (!retro_load_game(&game)) {
		fprintf(err, needsGraphics && !graphics ? "The core needs a kind of graphics context the tools don't offer.\n" : "The core wouldn't load this copy, or needs a system file of the console's that isn't there.\n");
		return 2;
	}
	retro_set_controller_port_device(0, DEVICE_JOYPAD);
	retro_get_system_av_info(&av);
	if (graphics) {
		const char* why = makeGraphics(av.maxWidth, av.maxHeight);
		if (why) {
			fprintf(err, "The core needs a graphics context, %s.\n", why);
			return 2;
		}
		graphics->contextReset();
	}
	wantedRate = getenv("DP_SOUND_RATE") ? atof(getenv("DP_SOUND_RATE")) : 0;
	// the GameCube's Dolphin answers a call its own way (calls.h); any other core, below
	if (calls && dlsym(library, "dreamports_gamecube_call")) return callServe(library);

	if (route) {
		// what the search says goes where the tools read it, which the core's own words never reach
		exSaid = out;
		exErrors = err;
		searchSize = retro_serialize_size();
		if (!searchSize) {
			fprintf(err, "The core can't copy its state out, which the search needs.\n");
			return 2;
		}
		struct ex_machine machine = { NULL, searchFrame, searchSize, searchSave, searchLoad, searchRead, searchSet, searchThread };
		return exploreRoute(machine, NULL, argv[4], 4);
	}

	// the console started and played for one frame, and then its functions called one at a time
	if (calls) {
		retro_run();
		int code = serveCalls(library);
		// it ends here as a recording does below, with what it said written: what a core tidies away as a program ends
		// stops PPSSPP's with an error, a thread of its own still running, which would hide how it ended and what it said
		handNow();
		endNow(code);
	}

	if (live) {
		uint32_t buttons;
		while (fread(&buttons, 4, 1, stdin) == 1) {
			held = buttons;
			sampleCount = 0;
			retro_run();
			writePicture();
			uint32_t size[2] = { screenW, screenH };
			hand(size, 4, 2);
			uint32_t count = sampleCount / 2;
			hand(&count, 4, 1);
			hand(samples, 2, sampleCount);
			handNow();
		}
		return 0;
	}

	long frames = atol(argv[3]);
	size_t buttonsSize, picturesSize, setsSize;
	uint32_t* buttons = readAll(argv[4], &buttonsSize);
	uint32_t* pictures = readAll(argv[6], &picturesSize);
	uint32_t* sets = readAll(argv[8], &setsSize);
	size_t pictureCount = picturesSize / 4, nextPicture = 0, setCount = setsSize / 16, nextSet = 0;
	FILE* soundFile = strcmp(argv[7], "-") ? fopen(argv[7], "wb") : NULL;
	uint8_t* memory = retro_get_memory_data(MEMORY_SYSTEM_RAM);
	size_t memorySize = retro_get_memory_size(MEMORY_SYSTEM_RAM);
	void (*drawList)(uint32_t*, uint32_t*) = dlsym(library, "dreamports_draw_list");
	FILE* drawsFile = getenv("DP_DRAWS") ? fopen(getenv("DP_DRAWS"), "wb") : NULL;
	if (drawsFile && !drawList) {
		fprintf(err, "The core keeps no draw lists, which this game is proven by.\n");
		return 2;
	}
	// and the sound list, what the console gave its sound chip, on a console whose emulator keeps one, with each frame's
	// samples as the core made them
	void (*soundList)(uint32_t*, uint32_t*) = dlsym(library, "dreamports_sound_list");
	FILE* exactFile = getenv("DP_SOUND_EXACT") ? fopen(getenv("DP_SOUND_EXACT"), "wb") : NULL;
	if (exactFile) exactSamples = malloc((exactRoom = sampleRoom ? sampleRoom : 1) * 2);
	if (exactFile && sampleRoom > exactRoom) exactSamples = realloc(exactSamples, (exactRoom = sampleRoom) * 2);
	FILE* soundsFile = getenv("DP_SOUNDS") ? fopen(getenv("DP_SOUNDS"), "wb") : NULL;
	if (soundsFile && !soundList) {
		fprintf(err, "The core keeps no sound lists, which this game's sound is proven by.\n");
		return 2;
	}
	// where the core keeps the console's memories: Play!'s name, or a name that starts as libretro's own, as Snes9x lets
	// out only those (snes9x.patch)
	const uint8_t* (*memories)(uint32_t, uint32_t, uint32_t) = dlsym(library, "dreamports_memory");
	if (!memories) memories = dlsym(library, "retro_dreamports_memory");
	heldOpen(memories, dlsym(library, "dreamports_memory_card"));
	if (startsOpen(dlsym(library, "dreamports_registers"), memories, dlsym(library, "dreamports_starts_layout"))) {
		// a core that tells of each instruction it's about to run, as the PlayStation's does with the tools' patch
		if (dlsym(library, "dreamports_watch_pc")) pcWatched |= 2;
	}
	// one of the two, or both, are told of each instruction such a core is about to run
	if (pcWatched) ((void (*)(void (*)(uint32_t))) dlsym(library, "dreamports_watch_pc"))(pcWatched == 1 ? ranReachedPc : pcWatched == 2 ? startsReached : reachedPc);
	size_t readsSize = 0;
	uint32_t* reads = getenv("DP_READS") ? readAll(getenv("DP_READS"), &readsSize) : NULL;
	size_t readCount = readsSize / 12, nextRead = 0;
	uint32_t* readValues = calloc(readCount ? readCount : 1, sizeof(uint32_t));
	for (long frame = 0; frame < frames; frame++) {
		held = (size_t) frame < buttonsSize / 4 ? buttons[frame] : 0;
		for (; nextSet < setCount && sets[nextSet * 4] == (uint32_t) frame; nextSet++) {
			uint32_t address = sets[nextSet * 4 + 1] - memoryBase, bytes = sets[nextSet * 4 + 2], value = sets[nextSet * 4 + 3];
			for (uint32_t i = 0; i < bytes && memory && address + i < memorySize; i++) memory[address + i] = value >> (i * 8);
		}
		sampleCount = 0;
		ran.frame = frame;
		startsFrame((uint32_t) frame);
		retro_run();
		// a core that makes the console's memory as it boots, in its first frame, has none to give before that
		if (!memory) {
			memory = retro_get_memory_data(MEMORY_SYSTEM_RAM);
			memorySize = retro_get_memory_size(MEMORY_SYSTEM_RAM);
		}
		noteSize(frame);
		// a core that starts its console in its first frame, as PPSSPP does, has its memory only then
		if (!memory || !memorySize) {
			memory = retro_get_memory_data(MEMORY_SYSTEM_RAM);
			memorySize = retro_get_memory_size(MEMORY_SYSTEM_RAM);
		}
		for (; nextRead < readCount && reads[nextRead * 3] == (uint32_t) frame; nextRead++) {
			uint32_t address = reads[nextRead * 3 + 1] - memoryBase, bytes = reads[nextRead * 3 + 2], value = 0;
			if (!memory || address + bytes > memorySize) {
				fprintf(err, "The tools can only read the console's work memory, and 0x%X isn't in it\n", address + memoryBase);
				return 2;
			}
			for (uint32_t i = 0; i < bytes; i++) value |= (uint32_t) memory[address + i] << (i * 8);
			readValues[nextRead] = value;
		}
		heldFrame(frame);
		uint32_t hash, plain, ranCount;
		hashOf(&hash, &plain);
		const uint32_t* ranNow = coreRan ? coreRan(&ranCount) : ranInFrame(&ranCount);
		hand(&hash, 4, 1);
		hand(&plain, 4, 1);
		hand(&ranCount, 4, 1);
		hand(ranNow, 4, ranCount);
		if (nextPicture < pictureCount && pictures[nextPicture] == (uint32_t) frame) {
			writePicture();
			nextPicture++;
		}
		if (soundFile) {
			uint32_t count = sampleCount / 2;
			fwrite(&count, 4, 1, soundFile);
			fwrite(samples, 2, sampleCount, soundFile);
		}
		if (drawsFile) {
			uint32_t drawn[2];
			drawList(&drawn[0], &drawn[1]);
			fwrite(drawn, 4, 2, drawsFile);
		}
		if (soundsFile) {
			uint32_t heard[2];
			soundList(&heard[0], &heard[1]);
			fwrite(heard, 4, 2, soundsFile);
		}
		if (exactFile) {
			uint32_t count = sampleCount / 2;
			fwrite(&count, 4, 1, exactFile);
			fwrite(exactSamples, 2, sampleCount, exactFile);
		}
	}
	if (soundsFile) fclose(soundsFile);
	if (exactFile) fclose(exactFile);
	if (soundFile) fclose(soundFile);
	if (drawsFile) fclose(drawsFile);
	ranClose();
	ps2Close();
	heldClose();
	startsClose();
	handNow();
	fprintf(err, "{\"cartridge\":%u,\"memory\":%u,\"rate\":%.17g,\"fps\":%g,\"sizes\":[", ran.functionCount ? ran.outside : 0, ran.functionCount ? ran.elsewhere : 0, wantedRate ? wantedRate : av.sampleRate, av.fps);
	for (size_t i = 0; i < sizeCount; i++) fprintf(err, "%s[%u,%u,%u]", i ? "," : "", sizes[i * 3], sizes[i * 3 + 1], sizes[i * 3 + 2]);
	fprintf(err, "],\"drawnBy\":\"%s\",\"reads\":[", drawnBy);
	for (size_t i = 0; i < readCount; i++) fprintf(err, "%s%u", i ? "," : "", readValues[i]);
	fprintf(err, "]}\n");
	// everything is written, so it ends here, at once (endNow)
	endNow(0);
	return 0;
}
