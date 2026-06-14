// IW3 MP controller proxy for mss32.dll
// Target: Call of Duty 4 MP.
// Build: i686-w64-mingw32-g++ -shared -O2 -std=c++17 -o mss32.dll src/controller_proxy.cpp mss32.def -luser32 -lkernel32
//
// This build avoids MSVC naked inline assembly. Runtime hooks are byte stubs.

static const char* CONTROLLER_PROXY_VERSION = "v14-github-ready";

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// -----------------------------------------------------------------------------
// Runtime-resolved game addresses. Avoid hard-coding one specific EXE offset set;
// the Steam CEG and retail 1.7 binaries can differ.
// -----------------------------------------------------------------------------
struct GameAddresses
{
    uintptr_t clCreateCmd;
    uintptr_t clMouseMove;
    uintptr_t inMouseMove;
    uintptr_t clKeyEvent;
    uintptr_t viewangles;   // float[3]
    uintptr_t keycatcher;   // int
    uintptr_t mouseBase;    // cl_mouseInput base, known 0x00C57930 in 1.7
    uintptr_t mouseDx;      // mouse delta ring x, mouseBase+0x25630
    uintptr_t mouseDy;      // mouse delta ring y, mouseBase+0x25638
    uintptr_t mouseIndex;   // mouse ring index, mouseBase+0x25640
    uintptr_t frameMsec;    // int frame_msec
    uintptr_t comPrintf;    // Com_Printf(int channel, const char* fmt, ...)
};

static GameAddresses g_addr = {};

static const int KEYCATCH_CONSOLE  = 0x01;
static const int KEYCATCH_MESSAGE  = 0x02;
static const int KEYCATCH_LOCATION = 0x08;
static const int KEYCATCH_UI       = 0x10;

// Key codes from KisakCOD/src/ui/keycodes.h.
static const int K_TAB        = 0x09;
static const int K_ENTER      = 0x0D;
static const int K_ESCAPE     = 0x1B;
static const int K_SPACE      = 0x20;
static const int K_UPARROW    = 0x9A;
static const int K_DOWNARROW  = 0x9B;
static const int K_LEFTARROW  = 0x9C;
static const int K_RIGHTARROW = 0x9D;
static const int K_MWHEELDOWN = 0xCD;

#pragma pack(push, 1)
struct usercmd_s
{
    int32_t serverTime;       // 0x00
    int32_t buttons;          // 0x04
    int32_t angles[3];        // 0x08, lower 16 bits are ANGLE2SHORT output
    uint8_t weapon;           // 0x14
    uint8_t offHandIndex;     // 0x15
    int8_t forwardmove;       // 0x16
    int8_t rightmove;         // 0x17
    float meleeChargeYaw;     // 0x18
    uint8_t meleeChargeDist;  // 0x1c
    char selectedLocation[2]; // 0x1d
    uint8_t _pad1f;           // 0x1f, compiler tail padding in the original layout
};
#pragma pack(pop)

static_assert(sizeof(usercmd_s) == 0x20, "usercmd_s must match IW3 MP network layout");

// SDL2 dynamic imports. This avoids needing SDL2 import libraries on the build host.
typedef int      (__cdecl *SDL_Init_t)(uint32_t flags);
typedef void     (__cdecl *SDL_GameControllerUpdate_t)(void);
typedef int      (__cdecl *SDL_NumJoysticks_t)(void);
typedef int      (__cdecl *SDL_IsGameController_t)(int joystick_index);
typedef void*    (__cdecl *SDL_GameControllerOpen_t)(int joystick_index);
typedef void     (__cdecl *SDL_GameControllerClose_t)(void* gamecontroller);
typedef int16_t  (__cdecl *SDL_GameControllerGetAxis_t)(void* gamecontroller, int axis);
typedef uint8_t  (__cdecl *SDL_GameControllerGetButton_t)(void* gamecontroller, int button);
typedef int      (__cdecl *SDL_GameControllerAddMappingsFromFile_t)(const char* file);
typedef const char* (__cdecl *SDL_GetError_t)(void);
typedef int      (__cdecl *SDL_SetHint_t)(const char* name, const char* value);
typedef int      (__cdecl *SDL_GameControllerHasSensor_t)(void* gamecontroller, int type);
typedef int      (__cdecl *SDL_GameControllerSetSensorEnabled_t)(void* gamecontroller, int type, int enabled);
typedef int      (__cdecl *SDL_GameControllerGetSensorData_t)(void* gamecontroller, int type, float* data, int num_values);

// XInput dynamic import fallback. Under Proton/Steam Input this is often more
// reliable for stick axes than SDL GameController.
struct XINPUT_GAMEPAD_PROXY
{
    WORD  wButtons;
    BYTE  bLeftTrigger;
    BYTE  bRightTrigger;
    SHORT sThumbLX;
    SHORT sThumbLY;
    SHORT sThumbRX;
    SHORT sThumbRY;
};

struct XINPUT_STATE_PROXY
{
    DWORD dwPacketNumber;
    XINPUT_GAMEPAD_PROXY Gamepad;
};

typedef DWORD (WINAPI *XInputGetState_t)(DWORD dwUserIndex, XINPUT_STATE_PROXY* pState);

enum
{
    SDL_INIT_GAMECONTROLLER = 0x00002000,
    SDL_INIT_SENSOR         = 0x00008000,

    SDL_SENSOR_INVALID = -1,
    SDL_SENSOR_UNKNOWN = 0,
    SDL_SENSOR_ACCEL   = 1,
    SDL_SENSOR_GYRO    = 2,

    SDL_CONTROLLER_AXIS_LEFTX        = 0,
    SDL_CONTROLLER_AXIS_LEFTY        = 1,
    SDL_CONTROLLER_AXIS_RIGHTX       = 2,
    SDL_CONTROLLER_AXIS_RIGHTY       = 3,
    SDL_CONTROLLER_AXIS_TRIGGERLEFT  = 4,
    SDL_CONTROLLER_AXIS_TRIGGERRIGHT = 5,

    SDL_CONTROLLER_BUTTON_A             = 0,
    SDL_CONTROLLER_BUTTON_B             = 1,
    SDL_CONTROLLER_BUTTON_X             = 2,
    SDL_CONTROLLER_BUTTON_Y             = 3,
    SDL_CONTROLLER_BUTTON_BACK          = 4,
    SDL_CONTROLLER_BUTTON_GUIDE         = 5,
    SDL_CONTROLLER_BUTTON_START         = 6,
    SDL_CONTROLLER_BUTTON_LEFTSTICK     = 7,
    SDL_CONTROLLER_BUTTON_RIGHTSTICK    = 8,
    SDL_CONTROLLER_BUTTON_LEFTSHOULDER  = 9,
    SDL_CONTROLLER_BUTTON_RIGHTSHOULDER = 10,
    SDL_CONTROLLER_BUTTON_DPAD_UP       = 11,
    SDL_CONTROLLER_BUTTON_DPAD_DOWN     = 12,
    SDL_CONTROLLER_BUTTON_DPAD_LEFT     = 13,
    SDL_CONTROLLER_BUTTON_DPAD_RIGHT    = 14,

    XINPUT_GAMEPAD_DPAD_UP        = 0x0001,
    XINPUT_GAMEPAD_DPAD_DOWN      = 0x0002,
    XINPUT_GAMEPAD_DPAD_LEFT      = 0x0004,
    XINPUT_GAMEPAD_DPAD_RIGHT     = 0x0008,
    XINPUT_GAMEPAD_START          = 0x0010,
    XINPUT_GAMEPAD_BACK           = 0x0020,
    XINPUT_GAMEPAD_LEFT_THUMB     = 0x0040,
    XINPUT_GAMEPAD_RIGHT_THUMB    = 0x0080,
    XINPUT_GAMEPAD_LEFT_SHOULDER  = 0x0100,
    XINPUT_GAMEPAD_RIGHT_SHOULDER = 0x0200,
    XINPUT_GAMEPAD_A              = 0x1000,
    XINPUT_GAMEPAD_B              = 0x2000,
    XINPUT_GAMEPAD_X              = 0x4000,
    XINPUT_GAMEPAD_Y              = 0x8000
};

static SDL_Init_t SDL_Init_p = nullptr;
static SDL_GameControllerUpdate_t SDL_GameControllerUpdate_p = nullptr;
static SDL_NumJoysticks_t SDL_NumJoysticks_p = nullptr;
static SDL_IsGameController_t SDL_IsGameController_p = nullptr;
static SDL_GameControllerOpen_t SDL_GameControllerOpen_p = nullptr;
static SDL_GameControllerClose_t SDL_GameControllerClose_p = nullptr;
static SDL_GameControllerGetAxis_t SDL_GameControllerGetAxis_p = nullptr;
static SDL_GameControllerGetButton_t SDL_GameControllerGetButton_p = nullptr;
static SDL_GameControllerAddMappingsFromFile_t SDL_GameControllerAddMappingsFromFile_p = nullptr;
static SDL_GetError_t SDL_GetError_p = nullptr;
static SDL_SetHint_t SDL_SetHint_p = nullptr;
static SDL_GameControllerHasSensor_t SDL_GameControllerHasSensor_p = nullptr;
static SDL_GameControllerSetSensorEnabled_t SDL_GameControllerSetSensorEnabled_p = nullptr;
static SDL_GameControllerGetSensorData_t SDL_GameControllerGetSensorData_p = nullptr;
static XInputGetState_t XInputGetState_p = nullptr;

static HINSTANCE g_self = nullptr;
static HANDLE g_log = INVALID_HANDLE_VALUE;
static void* g_controller = nullptr;
static bool g_sdlReady = false;
static bool g_sdlGyroAvailable = false;
static bool g_sdlGyroEnabled = false;
static bool g_xinputReady = false;
static DWORD g_xinputUser = 0xFFFFFFFFu;

static float g_moveDeadzone = 0.20f;
static float g_lookDeadzone = 0.18f;
static float g_mouseLookPixelsPerFrame = 28.0f;
static float g_directLookDegreesPerSecondYaw = 170.0f;
static float g_directLookDegreesPerSecondPitch = 120.0f;
// v12: default X inversion because some Proton/XInput mappings report right-stick X
// opposite to IW3 yaw direction. Set [look] invert_x=0 in controller_proxy.ini
// to restore the old v11 sign.
static bool g_invertLookX = true;
static bool g_invertLookY = false;
static bool g_enableGameplay = true;
static bool g_enableMenuKeys = true;
static bool g_enableMouseDeltaLook = false;
static bool g_enableDirectViewLook = true;
static bool g_enableDirectCmdMove = true;

static bool g_enableGyro = true;
static bool g_gyroAdsOnly = true;
static bool g_gyroInvertYaw = false;
static bool g_gyroInvertPitch = false;
static bool g_gyroUseRollForYaw = false;
static bool g_gyroPs5HidapiHints = true;
static int g_gyroYawAxis = 1;
static int g_gyroPitchAxis = 0;
static float g_gyroYawScale = 1.0f;
static float g_gyroPitchScale = 1.0f;
static float g_gyroDeadzone = 0.02f;
static float g_gyroSmoothing = 0.15f;
static float g_gyroFilteredYaw = 0.0f;
static float g_gyroFilteredPitch = 0.0f;

// -----------------------------------------------------------------------------
// Logging.
// -----------------------------------------------------------------------------
static void Log(const char* fmt, ...)
{
    if (g_log == INVALID_HANDLE_VALUE)
        return;

    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (n < 0)
        return;
    buf[sizeof(buf) - 1] = 0;

    DWORD written = 0;
    WriteFile(g_log, buf, (DWORD)strlen(buf), &written, nullptr);
    WriteFile(g_log, "\r\n", 2, &written, nullptr);
}

typedef void (__cdecl *Com_Printf_t)(int channel, const char* fmt, ...);

static void EnginePrint(const char* fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    if (n < 0)
        return;
    buf[sizeof(buf) - 1] = 0;

    Log("%s", buf);

    if (g_addr.comPrintf)
    {
        Com_Printf_t Com_Printf = (Com_Printf_t)g_addr.comPrintf;
        Com_Printf(14, "[pad] %s\n", buf);
    }
}

static void GetDllDirectory(char* out, DWORD outSize)
{
    out[0] = 0;
    GetModuleFileNameA(g_self, out, outSize);
    char* slash1 = strrchr(out, '\\');
    char* slash2 = strrchr(out, '/');
    char* slash = slash1 > slash2 ? slash1 : slash2;
    if (slash)
        slash[1] = 0;
}

static void InitLog()
{
    char dir[MAX_PATH];
    GetDllDirectory(dir, sizeof(dir));
    lstrcatA(dir, "controller_proxy.log");
    g_log = CreateFileA(dir, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}

static float GetPrivateProfileFloatA(const char* section, const char* key, float defValue, const char* path)
{
    char defBuf[64];
    char valBuf[64];
    snprintf(defBuf, sizeof(defBuf), "%.6f", defValue);
    GetPrivateProfileStringA(section, key, defBuf, valBuf, sizeof(valBuf), path);
    return (float)strtod(valBuf, nullptr);
}

static int ClampAxisIndex(int axis, int fallback)
{
    return (axis >= 0 && axis <= 2) ? axis : fallback;
}

static void LoadConfig()
{
    char path[MAX_PATH];
    GetDllDirectory(path, sizeof(path));
    lstrcatA(path, "controller_proxy.ini");

    g_invertLookX = GetPrivateProfileIntA("look", "invert_x", g_invertLookX ? 1 : 0, path) != 0;
    g_invertLookY = GetPrivateProfileIntA("look", "invert_y", g_invertLookY ? 1 : 0, path) != 0;

    g_enableGameplay = GetPrivateProfileIntA("general", "enable_gameplay", g_enableGameplay ? 1 : 0, path) != 0;
    g_enableMenuKeys = GetPrivateProfileIntA("general", "enable_menu_keys", g_enableMenuKeys ? 1 : 0, path) != 0;
    g_enableDirectViewLook = GetPrivateProfileIntA("look", "direct_view", g_enableDirectViewLook ? 1 : 0, path) != 0;
    g_enableMouseDeltaLook = GetPrivateProfileIntA("look", "mouse_delta", g_enableMouseDeltaLook ? 1 : 0, path) != 0;
    g_enableDirectCmdMove = GetPrivateProfileIntA("move", "direct_cmd", g_enableDirectCmdMove ? 1 : 0, path) != 0;

    g_enableGyro = GetPrivateProfileIntA("gyro", "enable", g_enableGyro ? 1 : 0, path) != 0;
    g_gyroAdsOnly = GetPrivateProfileIntA("gyro", "ads_only", g_gyroAdsOnly ? 1 : 0, path) != 0;
    g_gyroInvertYaw = GetPrivateProfileIntA("gyro", "invert_yaw", g_gyroInvertYaw ? 1 : 0, path) != 0;
    g_gyroInvertPitch = GetPrivateProfileIntA("gyro", "invert_pitch", g_gyroInvertPitch ? 1 : 0, path) != 0;
    g_gyroUseRollForYaw = GetPrivateProfileIntA("gyro", "use_roll_for_yaw", g_gyroUseRollForYaw ? 1 : 0, path) != 0;
    g_gyroPs5HidapiHints = GetPrivateProfileIntA("gyro", "ps5_hidapi_hints", g_gyroPs5HidapiHints ? 1 : 0, path) != 0;
    g_gyroYawAxis = ClampAxisIndex(GetPrivateProfileIntA("gyro", "yaw_axis", g_gyroYawAxis, path), 1);
    g_gyroPitchAxis = ClampAxisIndex(GetPrivateProfileIntA("gyro", "pitch_axis", g_gyroPitchAxis, path), 0);
    g_gyroYawScale = GetPrivateProfileFloatA("gyro", "yaw_scale", g_gyroYawScale, path);
    g_gyroPitchScale = GetPrivateProfileFloatA("gyro", "pitch_scale", g_gyroPitchScale, path);
    g_gyroDeadzone = GetPrivateProfileFloatA("gyro", "deadzone", g_gyroDeadzone, path);
    g_gyroSmoothing = GetPrivateProfileFloatA("gyro", "smoothing", g_gyroSmoothing, path);
    if (g_gyroSmoothing < 0.0f) g_gyroSmoothing = 0.0f;
    if (g_gyroSmoothing > 0.95f) g_gyroSmoothing = 0.95f;

    Log("config: invert_x=%d invert_y=%d gameplay=%d menu=%d direct_view=%d mouse_delta=%d direct_cmd_move=%d",
        g_invertLookX ? 1 : 0, g_invertLookY ? 1 : 0, g_enableGameplay ? 1 : 0, g_enableMenuKeys ? 1 : 0,
        g_enableDirectViewLook ? 1 : 0, g_enableMouseDeltaLook ? 1 : 0, g_enableDirectCmdMove ? 1 : 0);
    Log("config: gyro enable=%d ads_only=%d yaw_axis=%d pitch_axis=%d roll_yaw=%d inv_yaw=%d inv_pitch=%d yaw_scale=%.3f pitch_scale=%.3f deadzone=%.3f smoothing=%.3f ps5_hints=%d",
        g_enableGyro ? 1 : 0, g_gyroAdsOnly ? 1 : 0, g_gyroYawAxis, g_gyroPitchAxis, g_gyroUseRollForYaw ? 1 : 0,
        g_gyroInvertYaw ? 1 : 0, g_gyroInvertPitch ? 1 : 0, g_gyroYawScale, g_gyroPitchScale, g_gyroDeadzone, g_gyroSmoothing, g_gyroPs5HidapiHints ? 1 : 0);
}

// -----------------------------------------------------------------------------
// PE section + AOB scanning.
// -----------------------------------------------------------------------------
static bool GetSectionRange(HMODULE module, const char* sectionName, uint8_t** start, size_t* size)
{
    uint8_t* base = (uint8_t*)module;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE)
        return false;

    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE)
        return false;

    IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i)
    {
        char name[9];
        memcpy(name, sec[i].Name, 8);
        name[8] = 0;
        if (lstrcmpiA(name, sectionName) == 0)
        {
            *start = base + sec[i].VirtualAddress;
            *size = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize : sec[i].SizeOfRawData;
            return true;
        }
    }

    return false;
}

static bool MaskedEqual(const uint8_t* p, const uint8_t* pat, const char* mask, size_t len)
{
    for (size_t i = 0; i < len; ++i)
    {
        if (mask[i] == 'x' && p[i] != pat[i])
            return false;
    }
    return true;
}

static uintptr_t FindPattern(uint8_t* start, size_t size, const uint8_t* pat, const char* mask, size_t len)
{
    if (!start || !pat || !mask || len == 0 || size < len)
        return 0;

    for (size_t i = 0; i <= size - len; ++i)
    {
        if (MaskedEqual(start + i, pat, mask, len))
            return (uintptr_t)(start + i);
    }

    return 0;
}

static bool FindCreateCmd(uint8_t* text, size_t textSize)
{
    static const uint8_t pat[] = {
        0x83,0xEC,0x10,0xD9,0x05,0,0,0,0,0x57,0x8B,0xF8,0xD9,0x5C,0x24,0x08,
        0x8B,0xC6,0xE8,0,0,0,0,0x33,0xC0,0x89,0x07,0x89,0x47,0x04,0x89,0x47,0x08
    };
    static const char mask[] = "xxxxx????xxxxxxxxxx????xxxxxxxxxx";

    uintptr_t p = FindPattern(text, textSize, pat, mask, sizeof(pat));
    if (!p)
        return false;

    g_addr.clCreateCmd = p;
    g_addr.viewangles = *(uint32_t*)(p + 5);

    // In the known 1.7 MP path, CL_CreateCmd checks keycatcher with:
    // A1 <keycatcher> C1 E8 03 A8 01
    for (size_t i = 0; i < 160; ++i)
    {
        uint8_t* q = (uint8_t*)p + i;
        if (q[0] == 0xA1 && q[5] == 0xC1 && q[6] == 0xE8 && q[7] == 0x03 && q[8] == 0xA8 && q[9] == 0x01)
        {
            g_addr.keycatcher = *(uint32_t*)(q + 1);
            break;
        }
    }

    return true;
}

static bool FindInMouseMove(uint8_t* text, size_t textSize)
{
    static const uint8_t pat[] = {
        0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x83,0xEC,0x08,0x56,0x57,0xFF,0x15,
        0,0,0,0,0x3B,0x05,0,0,0,0,0x0F,0x85
    };
    static const char mask[] = "xxxxxxxxxxxxx????xx????xx";

    uintptr_t p = FindPattern(text, textSize, pat, mask, sizeof(pat));
    if (!p)
        return false;

    g_addr.inMouseMove = p;
    return true;
}

static bool FindCLMouseMove(uint8_t* text, size_t textSize)
{
    // CL_MouseMove(localClientNum in EAX, usercmd_s* cmd as cdecl stack arg).
    // Known 1.7 bytes at 0x0045F7B0.
    static const uint8_t pat[] = {
        0x83,0xEC,0x4C,0x53,0x8B,0x5C,0x24,0x54,0x56,0x57,0x8B,0xF8,
        0x8D,0x54,0x24,0x10,0x8D,0x74,0x24,0x14,0xB8,0,0,0,0,0xE8
    };
    static const char mask[] = "xxxxxxxxxxxxxxxxxxxxx????x";

    uintptr_t p = FindPattern(text, textSize, pat, mask, sizeof(pat));
    if (!p)
        return false;

    g_addr.clMouseMove = p;

    // CL_MouseMove contains: B8 <mouseBase>; call CL_GetMouseMovement
    // In 1.7 this is B8 30 79 C5 00, and the helper uses:
    //   mouseBase+0x25630 = x delta ring
    //   mouseBase+0x25638 = y delta ring
    //   mouseBase+0x25640 = ring index
    if (*(uint8_t*)(p + 20) == 0xB8)
    {
        g_addr.mouseBase = *(uint32_t*)(p + 21);
        g_addr.mouseDx = g_addr.mouseBase + 0x25630;
        g_addr.mouseDy = g_addr.mouseBase + 0x25638;
        g_addr.mouseIndex = g_addr.mouseBase + 0x25640;
    }

    for (size_t i = 0; i < 0x60; ++i)
    {
        uint8_t* q = (uint8_t*)p + i;
        if (q[0] == 0x8B && q[1] == 0x35)
        {
            g_addr.frameMsec = *(uint32_t*)(q + 2);
            break;
        }
    }

    // Known 1.7 CL_MouseMove contains: push 0x0e; call Com_Printf.
    for (size_t i = 0; i < 0x180; ++i)
    {
        uint8_t* q = (uint8_t*)p + i;
        if (q[0] == 0x6A && q[1] == 0x0E && q[2] == 0xE8)
        {
            int32_t rel = *(int32_t*)(q + 3);
            g_addr.comPrintf = (uintptr_t)(q + 7 + rel);
            break;
        }
    }

    return true;
}

static bool FindKeyEvent(uint8_t* text, size_t textSize)
{
    static const uint8_t pat[] = {
        0x8B,0x44,0x24,0x0C,0x81,0xEC,0x04,0x04,0x00,0x00,0x53,
        0x8B,0x9C,0x24,0x0C,0x04,0x00,0x00,0x69,0xDB,0x28,0x0D,0x00,0x00,0x55
    };
    static const char mask[] = "xxxxxxxxxxxxxxxxxxxxxxxxx";

    uintptr_t p = FindPattern(text, textSize, pat, mask, sizeof(pat));
    if (!p)
        return false;

    g_addr.clKeyEvent = p;
    return true;
}

static bool ResolveGameAddresses()
{
    HMODULE exe = GetModuleHandleA(nullptr);
    uint8_t* text = nullptr;
    size_t textSize = 0;

    if (!GetSectionRange(exe, ".text", &text, &textSize))
    {
        Log("failed to locate main module .text section");
        return false;
    }

    bool okCreate = FindCreateCmd(text, textSize);
    bool okCLMouse = FindCLMouseMove(text, textSize);
    bool okMouse = FindInMouseMove(text, textSize);
    bool okKey = FindKeyEvent(text, textSize);

    Log("resolver: .text=%p size=0x%08X", text, (unsigned)textSize);
    Log("resolver: CL_CreateCmd=0x%08X CL_MouseMove=0x%08X viewangles=0x%08X keycatcher=0x%08X", (unsigned)g_addr.clCreateCmd, (unsigned)g_addr.clMouseMove, (unsigned)g_addr.viewangles, (unsigned)g_addr.keycatcher);
    Log("resolver: IN_MouseMove=0x%08X CL_KeyEvent=0x%08X Com_Printf=0x%08X", (unsigned)g_addr.inMouseMove, (unsigned)g_addr.clKeyEvent, (unsigned)g_addr.comPrintf);
    Log("resolver: mouseBase=0x%08X mouseDx=0x%08X mouseDy=0x%08X mouseIndex=0x%08X frameMsec=0x%08X", (unsigned)g_addr.mouseBase, (unsigned)g_addr.mouseDx, (unsigned)g_addr.mouseDy, (unsigned)g_addr.mouseIndex, (unsigned)g_addr.frameMsec);

    if (!okCreate)
        Log("resolver failed: CL_CreateCmd signature not found; viewangles/keycatcher resolution may be disabled");
    if (!okCLMouse)
        Log("resolver failed: CL_MouseMove signature not found; gameplay movement/look hook disabled");
    if (!okMouse)
        Log("resolver failed: IN_MouseMove signature not found; menu/key hook disabled");
    if (!okKey)
        Log("resolver failed: CL_KeyEvent signature not found; synthesized keys disabled");
    if (okCreate && !g_addr.keycatcher)
        Log("resolver warning: keycatcher not found in CL_CreateCmd; UI-mode detection disabled");

    return okCreate || okCLMouse || okMouse || okKey;
}

// -----------------------------------------------------------------------------
// Hook helpers. Uses absolute push/ret jumps, so no +/-2GB relative-jump issue.
// -----------------------------------------------------------------------------
struct HookRecord
{
    void* target;
    uint8_t original[16];
    size_t length;
    void* trampoline;
    void* gate;
};

static HookRecord g_clMouseMoveHook = {};
static HookRecord g_mouseMoveHook = {};

static void EmitU32(uint8_t*& p, uintptr_t v)
{
    *(uint32_t*)p = (uint32_t)v;
    p += 4;
}

static void EmitAbsJump(uint8_t*& p, void* dst)
{
    *p++ = 0x68;            // push imm32
    EmitU32(p, (uintptr_t)dst);
    *p++ = 0xC3;            // ret
}

static bool PatchAbsJump(void* src, void* dst, size_t patchLen)
{
    if (patchLen < 6 || patchLen > 16)
        return false;

    DWORD oldProtect = 0;
    if (!VirtualProtect(src, patchLen, PAGE_EXECUTE_READWRITE, &oldProtect))
        return false;

    uint8_t patch[16];
    memset(patch, 0x90, sizeof(patch));
    uint8_t* p = patch;
    EmitAbsJump(p, dst);
    memcpy(src, patch, patchLen);

    FlushInstructionCache(GetCurrentProcess(), src, patchLen);

    DWORD dummy = 0;
    VirtualProtect(src, patchLen, oldProtect, &dummy);
    return true;
}

static void* AllocExec(size_t size)
{
    return VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
}

static void* MakeTrampoline(void* target, size_t stolenLen)
{
    uint8_t* mem = (uint8_t*)AllocExec(stolenLen + 16);
    if (!mem)
        return nullptr;

    memcpy(mem, target, stolenLen);
    uint8_t* p = mem + stolenLen;
    EmitAbsJump(p, (uint8_t*)target + stolenLen);
    FlushInstructionCache(GetCurrentProcess(), mem, stolenLen + 16);
    return mem;
}

extern "C" void __cdecl ApplyControllerMouseMovePre(usercmd_s* cmd);
extern "C" void __cdecl ApplyControllerMouseMovePost(usercmd_s* cmd);
extern "C" void __cdecl ControllerFrame(void);

static void* MakeCdecl1PrePostGate(void* trampoline, void (__cdecl *preFunc)(usercmd_s*), void (__cdecl *postFunc)(usercmd_s*))
{
    uint8_t* mem = (uint8_t*)AllocExec(128);
    if (!mem)
        return nullptr;

    uint8_t* p = mem;
    // CL_MouseMove is called as: push cmd; eax=localClientNum; call CL_MouseMove.
    // Entry stack is [ret_to_caller, cmd].
    // Pre runs before the original, so synthetic mouse deltas are consumed by CL_MouseMove.
    *p++ = 0x9C;                                                    // pushfd
    *p++ = 0x60;                                                    // pushad
    *p++ = 0xFF; *p++ = 0x74; *p++ = 0x24; *p++ = 0x28;             // push dword ptr [esp+40] -> cmd
    *p++ = 0xB8; EmitU32(p, (uintptr_t)preFunc);                    // mov eax, preFunc
    *p++ = 0xFF; *p++ = 0xD0;                                       // call eax
    *p++ = 0x83; *p++ = 0xC4; *p++ = 0x04;                          // add esp, 4
    *p++ = 0x61;                                                    // popad
    *p++ = 0x9D;                                                    // popfd

    // Duplicate cmd before calling the trampoline so original CL_MouseMove sees cmd at [esp+4].
    *p++ = 0xFF; *p++ = 0x74; *p++ = 0x24; *p++ = 0x04;             // push dword ptr [esp+4]
    *p++ = 0xBA; EmitU32(p, (uintptr_t)trampoline);                 // mov edx, trampoline
    *p++ = 0xFF; *p++ = 0xD2;                                       // call edx
    *p++ = 0x83; *p++ = 0xC4; *p++ = 0x04;                          // add esp, 4

    // Post runs after original CL_MouseMove and before CL_FinishMove.
    *p++ = 0x9C;                                                    // pushfd
    *p++ = 0x60;                                                    // pushad
    *p++ = 0xFF; *p++ = 0x74; *p++ = 0x24; *p++ = 0x28;             // push dword ptr [esp+40] -> cmd
    *p++ = 0xB8; EmitU32(p, (uintptr_t)postFunc);                   // mov eax, postFunc
    *p++ = 0xFF; *p++ = 0xD0;                                       // call eax
    *p++ = 0x83; *p++ = 0xC4; *p++ = 0x04;                          // add esp, 4
    *p++ = 0x61;                                                    // popad
    *p++ = 0x9D;                                                    // popfd
    *p++ = 0xC3;                                                    // ret

    FlushInstructionCache(GetCurrentProcess(), mem, 128);
    return mem;
}

static void* MakeVoidPostGate(void* trampoline, void (__cdecl *postFunc)(void))
{
    uint8_t* mem = (uint8_t*)AllocExec(48);
    if (!mem)
        return nullptr;

    uint8_t* p = mem;
    *p++ = 0xBA; EmitU32(p, (uintptr_t)trampoline);              // mov edx, trampoline
    *p++ = 0xFF; *p++ = 0xD2;                                    // call edx
    *p++ = 0x9C;                                                  // pushfd
    *p++ = 0x60;                                                  // pushad
    *p++ = 0xB8; EmitU32(p, (uintptr_t)postFunc);                 // mov eax, postFunc
    *p++ = 0xFF; *p++ = 0xD0;                                    // call eax
    *p++ = 0x61;                                                  // popad
    *p++ = 0x9D;                                                  // popfd
    *p++ = 0xC3;                                                  // ret

    FlushInstructionCache(GetCurrentProcess(), mem, 48);
    return mem;
}

static bool InstallCLMouseMoveHook()
{
    if (!g_addr.clMouseMove)
        return false;

    void* target = (void*)g_addr.clMouseMove;
    const size_t len = 8; // sub esp,4c; push ebx; mov ebx,[esp+54]

    memcpy(g_clMouseMoveHook.original, target, len);
    g_clMouseMoveHook.target = target;
    g_clMouseMoveHook.length = len;
    g_clMouseMoveHook.trampoline = MakeTrampoline(target, len);
    if (!g_clMouseMoveHook.trampoline)
        return false;

    g_clMouseMoveHook.gate = MakeCdecl1PrePostGate(g_clMouseMoveHook.trampoline, &ApplyControllerMouseMovePre, &ApplyControllerMouseMovePost);
    if (!g_clMouseMoveHook.gate)
        return false;

    if (!PatchAbsJump(target, g_clMouseMoveHook.gate, len))
        return false;

    Log("Installed CL_MouseMove pre/post hook: target=0x%08X trampoline=%p gate=%p", (unsigned)g_addr.clMouseMove, g_clMouseMoveHook.trampoline, g_clMouseMoveHook.gate);
    return true;
}

static bool InstallMouseMoveHook()
{
    if (!g_addr.inMouseMove)
        return false;

    void* target = (void*)g_addr.inMouseMove;
    const size_t len = 9; // copy-safe prologue: push ebp; mov ebp,esp; and esp,-8; sub esp,8

    memcpy(g_mouseMoveHook.original, target, len);
    g_mouseMoveHook.target = target;
    g_mouseMoveHook.length = len;
    g_mouseMoveHook.trampoline = MakeTrampoline(target, len);
    if (!g_mouseMoveHook.trampoline)
        return false;

    g_mouseMoveHook.gate = MakeVoidPostGate(g_mouseMoveHook.trampoline, &ControllerFrame);
    if (!g_mouseMoveHook.gate)
        return false;

    if (!PatchAbsJump(target, g_mouseMoveHook.gate, len))
        return false;

    Log("Installed IN_MouseMove post hook: target=0x%08X trampoline=%p gate=%p", (unsigned)g_addr.inMouseMove, g_mouseMoveHook.trampoline, g_mouseMoveHook.gate);
    return true;
}

// -----------------------------------------------------------------------------
// SDL/controller helpers.
// -----------------------------------------------------------------------------
template <typename T>
static T LoadProcAs(HMODULE dll, const char* name)
{
    FARPROC p = GetProcAddress(dll, name);
    if (!p)
    {
        Log("missing SDL2 export: %s", name);
        return nullptr;
    }

    // MinGW declares FARPROC as stdcall and SDL2 exports are cdecl.
    // Casting through an integer avoids -Wcast-function-type noise while
    // preserving the raw procedure address returned by GetProcAddress.
    return reinterpret_cast<T>(reinterpret_cast<uintptr_t>(p));
}

static void EnableSdlGyroForOpenController(const char* reason)
{
    g_sdlGyroAvailable = false;
    g_sdlGyroEnabled = false;

    if (!g_enableGyro || !g_controller)
        return;

    if (!SDL_GameControllerHasSensor_p || !SDL_GameControllerSetSensorEnabled_p || !SDL_GameControllerGetSensorData_p)
    {
        Log("SDL gyro unavailable: SDL2.dll does not export controller sensor APIs");
        EnginePrint("gyro unavailable: SDL2.dll lacks controller sensor APIs");
        return;
    }

    if (!SDL_GameControllerHasSensor_p(g_controller, SDL_SENSOR_GYRO))
    {
        Log("SDL gyro unavailable: controller reports no SDL_SENSOR_GYRO (%s)", reason ? reason : "open");
        EnginePrint("gyro unavailable: controller reports no sensor");
        return;
    }

    g_sdlGyroAvailable = true;
    int rc = SDL_GameControllerSetSensorEnabled_p(g_controller, SDL_SENSOR_GYRO, 1);
    if (rc == 0)
    {
        g_sdlGyroEnabled = true;
        Log("SDL gyro enabled (%s)", reason ? reason : "open");
        EnginePrint("gyro enabled via SDL");
    }
    else
    {
        Log("SDL gyro enable failed: %s", SDL_GetError_p ? SDL_GetError_p() : "unknown");
        EnginePrint("gyro enable failed: %s", SDL_GetError_p ? SDL_GetError_p() : "unknown");
    }
}

static bool InitSDL()
{
    char dir[MAX_PATH];
    GetDllDirectory(dir, sizeof(dir));

    char sdlPath[MAX_PATH];
    lstrcpyA(sdlPath, dir);
    lstrcatA(sdlPath, "SDL2.dll");

    HMODULE sdl = LoadLibraryA(sdlPath);
    if (!sdl)
        sdl = LoadLibraryA("SDL2.dll");
    if (!sdl)
    {
        Log("SDL2.dll not found; controller support disabled");
        return false;
    }

    SDL_SetHint_p = LoadProcAs<SDL_SetHint_t>(sdl, "SDL_SetHint");
    if (SDL_SetHint_p && g_gyroPs5HidapiHints)
    {
        SDL_SetHint_p("SDL_JOYSTICK_HIDAPI", "1");
        SDL_SetHint_p("SDL_JOYSTICK_HIDAPI_PS5", "1");
        SDL_SetHint_p("SDL_JOYSTICK_HIDAPI_PS5_RUMBLE", "1");
        Log("SDL PS5 HIDAPI hints enabled");
    }

    SDL_Init_p = LoadProcAs<SDL_Init_t>(sdl, "SDL_Init");
    SDL_GameControllerUpdate_p = LoadProcAs<SDL_GameControllerUpdate_t>(sdl, "SDL_GameControllerUpdate");
    SDL_NumJoysticks_p = LoadProcAs<SDL_NumJoysticks_t>(sdl, "SDL_NumJoysticks");
    SDL_IsGameController_p = LoadProcAs<SDL_IsGameController_t>(sdl, "SDL_IsGameController");
    SDL_GameControllerOpen_p = LoadProcAs<SDL_GameControllerOpen_t>(sdl, "SDL_GameControllerOpen");
    SDL_GameControllerClose_p = LoadProcAs<SDL_GameControllerClose_t>(sdl, "SDL_GameControllerClose");
    SDL_GameControllerGetAxis_p = LoadProcAs<SDL_GameControllerGetAxis_t>(sdl, "SDL_GameControllerGetAxis");
    SDL_GameControllerGetButton_p = LoadProcAs<SDL_GameControllerGetButton_t>(sdl, "SDL_GameControllerGetButton");
    SDL_GameControllerAddMappingsFromFile_p = LoadProcAs<SDL_GameControllerAddMappingsFromFile_t>(sdl, "SDL_GameControllerAddMappingsFromFile");
    SDL_GetError_p = LoadProcAs<SDL_GetError_t>(sdl, "SDL_GetError");
    SDL_GameControllerHasSensor_p = LoadProcAs<SDL_GameControllerHasSensor_t>(sdl, "SDL_GameControllerHasSensor");
    SDL_GameControllerSetSensorEnabled_p = LoadProcAs<SDL_GameControllerSetSensorEnabled_t>(sdl, "SDL_GameControllerSetSensorEnabled");
    SDL_GameControllerGetSensorData_p = LoadProcAs<SDL_GameControllerGetSensorData_t>(sdl, "SDL_GameControllerGetSensorData");

    if (!SDL_Init_p || !SDL_GameControllerUpdate_p || !SDL_NumJoysticks_p || !SDL_IsGameController_p ||
        !SDL_GameControllerOpen_p || !SDL_GameControllerGetAxis_p || !SDL_GameControllerGetButton_p)
    {
        Log("SDL2 import resolution failed");
        return false;
    }

    uint32_t sdlInitFlags = SDL_INIT_GAMECONTROLLER | (g_enableGyro ? SDL_INIT_SENSOR : 0);
    if (SDL_Init_p(sdlInitFlags) != 0)
    {
        Log("SDL_Init(controller/sensor) failed: %s", SDL_GetError_p ? SDL_GetError_p() : "unknown");
        return false;
    }

    if (SDL_GameControllerAddMappingsFromFile_p)
    {
        char mapPath[MAX_PATH];
        lstrcpyA(mapPath, dir);
        lstrcatA(mapPath, "gamecontrollerdb.txt");
        int added = SDL_GameControllerAddMappingsFromFile_p(mapPath);
        Log("SDL controller mappings added: %d", added);
    }

    g_sdlReady = true;

    int count = SDL_NumJoysticks_p();
    Log("SDL joystick count: %d", count);

    for (int i = 0; i < count; ++i)
    {
        if (SDL_IsGameController_p(i))
        {
            g_controller = SDL_GameControllerOpen_p(i);
            if (g_controller)
            {
                Log("opened SDL controller index %d", i);
                EnableSdlGyroForOpenController("initial open");
                return true;
            }
        }
    }

    Log("no SDL game controller opened yet");
    return true;
}

static bool InitXInput()
{
    const char* dlls[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    HMODULE xinput = nullptr;

    for (int i = 0; i < 3 && !xinput; ++i)
        xinput = LoadLibraryA(dlls[i]);

    if (!xinput)
    {
        Log("XInput DLL not found; XInput fallback disabled");
        return false;
    }

    XInputGetState_p = LoadProcAs<XInputGetState_t>(xinput, "XInputGetState");
    if (!XInputGetState_p)
    {
        Log("XInputGetState not found; XInput fallback disabled");
        return false;
    }

    g_xinputReady = true;
    for (DWORD i = 0; i < 4; ++i)
    {
        XINPUT_STATE_PROXY st;
        memset(&st, 0, sizeof(st));
        if (XInputGetState_p(i, &st) == 0)
        {
            g_xinputUser = i;
            Log("opened XInput controller user %u", (unsigned)i);
            return true;
        }
    }

    Log("XInput ready, no controller connected yet");
    return true;
}

static bool TryOpenXInput()
{
    if (!g_xinputReady || !XInputGetState_p)
        return false;

    if (g_xinputUser != 0xFFFFFFFFu)
        return true;

    for (DWORD i = 0; i < 4; ++i)
    {
        XINPUT_STATE_PROXY st;
        memset(&st, 0, sizeof(st));
        if (XInputGetState_p(i, &st) == 0)
        {
            g_xinputUser = i;
            EnginePrint("opened XInput controller user %u", (unsigned)i);
            return true;
        }
    }

    return false;
}

static void TryOpenController()
{
    if (!g_sdlReady || g_controller || !SDL_NumJoysticks_p || !SDL_IsGameController_p || !SDL_GameControllerOpen_p)
        return;

    int count = SDL_NumJoysticks_p();
    for (int i = 0; i < count; ++i)
    {
        if (SDL_IsGameController_p(i))
        {
            g_controller = SDL_GameControllerOpen_p(i);
            if (g_controller)
            {
                Log("hot/opened SDL controller index %d", i);
                EnableSdlGyroForOpenController("late open");
                return;
            }
        }
    }
}

static float ApplyDeadzone(int16_t raw, float deadzone)
{
    float v = raw >= 0 ? (float)raw / 32767.0f : (float)raw / 32768.0f;

    if (v > -deadzone && v < deadzone)
        return 0.0f;

    if (v > 0.0f)
        return (v - deadzone) / (1.0f - deadzone);

    return (v + deadzone) / (1.0f - deadzone);
}

static int8_t StickToMove(float v)
{
    int iv = (int)(v * 127.0f);
    if (iv > 127) iv = 127;
    if (iv < -127) iv = -127;
    return (int8_t)iv;
}

static float ApplyDeadzoneFloat(float v, float deadzone)
{
    if (v > -deadzone && v < deadzone)
        return 0.0f;

    if (v > 0.0f)
        return (v - deadzone) / (1.0f - deadzone);

    return (v + deadzone) / (1.0f - deadzone);
}

static int16_t AxisRaw(int sdlAxis)
{
    if (!g_controller || !SDL_GameControllerGetAxis_p)
        return 0;
    return SDL_GameControllerGetAxis_p(g_controller, sdlAxis);
}

struct ControllerState
{
    bool valid;
    const char* source;
    float lx;
    float ly;
    float rx;
    float ry;
    float lt;
    float rt;
    bool a;
    bool b;
    bool x;
    bool y;
    bool back;
    bool start;
    bool leftStick;
    bool rightStick;
    bool leftShoulder;
    bool rightShoulder;
    bool dpadUp;
    bool dpadDown;
    bool dpadLeft;
    bool dpadRight;
    bool gyroValid;
    float gyro[3];
};

static bool SdlButton(int sdlButton)
{
    return g_controller && SDL_GameControllerGetButton_p && SDL_GameControllerGetButton_p(g_controller, sdlButton) != 0;
}

static float SdlTrigger01(int axis)
{
    int16_t raw = AxisRaw(axis);
    if (raw <= 0)
        return 0.0f;
    return (float)raw / 32767.0f;
}

static bool ReadXInputState(ControllerState* out)
{
    if (!out || !g_xinputReady || !XInputGetState_p)
        return false;

    if (!TryOpenXInput())
        return false;

    XINPUT_STATE_PROXY st;
    memset(&st, 0, sizeof(st));
    if (XInputGetState_p(g_xinputUser, &st) != 0)
    {
        g_xinputUser = 0xFFFFFFFFu;
        return false;
    }

    WORD b = st.Gamepad.wButtons;
    out->valid = true;
    out->source = "xinput";
    out->lx = ApplyDeadzoneFloat(st.Gamepad.sThumbLX >= 0 ? (float)st.Gamepad.sThumbLX / 32767.0f : (float)st.Gamepad.sThumbLX / 32768.0f, g_moveDeadzone);
    out->ly = ApplyDeadzoneFloat(st.Gamepad.sThumbLY >= 0 ? (float)st.Gamepad.sThumbLY / 32767.0f : (float)st.Gamepad.sThumbLY / 32768.0f, g_moveDeadzone);
    out->rx = ApplyDeadzoneFloat(st.Gamepad.sThumbRX >= 0 ? (float)st.Gamepad.sThumbRX / 32767.0f : (float)st.Gamepad.sThumbRX / 32768.0f, g_lookDeadzone);
    out->ry = ApplyDeadzoneFloat(st.Gamepad.sThumbRY >= 0 ? (float)st.Gamepad.sThumbRY / 32767.0f : (float)st.Gamepad.sThumbRY / 32768.0f, g_lookDeadzone);
    out->lt = (float)st.Gamepad.bLeftTrigger / 255.0f;
    out->rt = (float)st.Gamepad.bRightTrigger / 255.0f;
    out->a = (b & XINPUT_GAMEPAD_A) != 0;
    out->b = (b & XINPUT_GAMEPAD_B) != 0;
    out->x = (b & XINPUT_GAMEPAD_X) != 0;
    out->y = (b & XINPUT_GAMEPAD_Y) != 0;
    out->back = (b & XINPUT_GAMEPAD_BACK) != 0;
    out->start = (b & XINPUT_GAMEPAD_START) != 0;
    out->leftStick = (b & XINPUT_GAMEPAD_LEFT_THUMB) != 0;
    out->rightStick = (b & XINPUT_GAMEPAD_RIGHT_THUMB) != 0;
    out->leftShoulder = (b & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0;
    out->rightShoulder = (b & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
    out->dpadUp = (b & XINPUT_GAMEPAD_DPAD_UP) != 0;
    out->dpadDown = (b & XINPUT_GAMEPAD_DPAD_DOWN) != 0;
    out->dpadLeft = (b & XINPUT_GAMEPAD_DPAD_LEFT) != 0;
    out->dpadRight = (b & XINPUT_GAMEPAD_DPAD_RIGHT) != 0;
    return true;
}

static bool ReadSDLState(ControllerState* out)
{
    if (!out || !g_sdlReady)
        return false;

    if (!g_controller)
        TryOpenController();
    if (!g_controller)
        return false;

    SDL_GameControllerUpdate_p();

    out->valid = true;
    out->source = "sdl";
    out->lx = ApplyDeadzone(AxisRaw(SDL_CONTROLLER_AXIS_LEFTX), g_moveDeadzone);
    out->ly = -ApplyDeadzone(AxisRaw(SDL_CONTROLLER_AXIS_LEFTY), g_moveDeadzone);
    out->rx = ApplyDeadzone(AxisRaw(SDL_CONTROLLER_AXIS_RIGHTX), g_lookDeadzone);
    out->ry = -ApplyDeadzone(AxisRaw(SDL_CONTROLLER_AXIS_RIGHTY), g_lookDeadzone);
    out->lt = SdlTrigger01(SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    out->rt = SdlTrigger01(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    out->a = SdlButton(SDL_CONTROLLER_BUTTON_A);
    out->b = SdlButton(SDL_CONTROLLER_BUTTON_B);
    out->x = SdlButton(SDL_CONTROLLER_BUTTON_X);
    out->y = SdlButton(SDL_CONTROLLER_BUTTON_Y);
    out->back = SdlButton(SDL_CONTROLLER_BUTTON_BACK);
    out->start = SdlButton(SDL_CONTROLLER_BUTTON_START);
    out->leftStick = SdlButton(SDL_CONTROLLER_BUTTON_LEFTSTICK);
    out->rightStick = SdlButton(SDL_CONTROLLER_BUTTON_RIGHTSTICK);
    out->leftShoulder = SdlButton(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
    out->rightShoulder = SdlButton(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
    out->dpadUp = SdlButton(SDL_CONTROLLER_BUTTON_DPAD_UP);
    out->dpadDown = SdlButton(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
    out->dpadLeft = SdlButton(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
    out->dpadRight = SdlButton(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);

    out->gyroValid = false;
    out->gyro[0] = out->gyro[1] = out->gyro[2] = 0.0f;
    if (g_enableGyro && g_sdlGyroEnabled && SDL_GameControllerGetSensorData_p)
    {
        float data[3] = { 0.0f, 0.0f, 0.0f };
        if (SDL_GameControllerGetSensorData_p(g_controller, SDL_SENSOR_GYRO, data, 3) == 0)
        {
            out->gyroValid = true;
            out->gyro[0] = data[0];
            out->gyro[1] = data[1];
            out->gyro[2] = data[2];
        }
    }
    return true;
}

static float AxisMagnitude4(const ControllerState& s)
{
    float a = s.lx; if (a < 0) a = -a;
    float b = s.ly; if (b < 0) b = -b;
    float c = s.rx; if (c < 0) c = -c;
    float d = s.ry; if (d < 0) d = -d;
    return a + b + c + d;
}

static float ActivityScore(const ControllerState& s)
{
    float score = AxisMagnitude4(s) + s.lt + s.rt;
    if (s.gyroValid)
        score += 0.25f;
    if (s.a || s.b || s.x || s.y || s.back || s.start ||
        s.leftStick || s.rightStick || s.leftShoulder || s.rightShoulder ||
        s.dpadUp || s.dpadDown || s.dpadLeft || s.dpadRight)
    {
        score += 0.5f;
    }
    return score;
}

static bool ReadControllerState(ControllerState* out)
{
    if (!out)
        return false;

    ControllerState sdl;
    ControllerState xi;
    memset(&sdl, 0, sizeof(sdl));
    memset(&xi, 0, sizeof(xi));

    bool haveSDL = ReadSDLState(&sdl);
    bool haveXI = ReadXInputState(&xi);

    if (haveSDL && haveXI)
    {
        float sdlScore = ActivityScore(sdl);
        float xiScore = ActivityScore(xi);
        *out = (xiScore >= sdlScore) ? xi : sdl;
        if (sdl.gyroValid && !out->gyroValid)
        {
            out->gyroValid = true;
            out->gyro[0] = sdl.gyro[0];
            out->gyro[1] = sdl.gyro[1];
            out->gyro[2] = sdl.gyro[2];
            out->source = (out->source && strcmp(out->source, "xinput") == 0) ? "xinput+sdlgyro" : out->source;
        }
        return true;
    }

    if (haveXI)
    {
        *out = xi;
        return true;
    }

    if (haveSDL)
    {
        *out = sdl;
        return true;
    }

    return false;
}

// -----------------------------------------------------------------------------
// Game command hook.
// -----------------------------------------------------------------------------
static int ClampCharInt(int v)
{
    if (v > 127)
        return 127;
    if (v < -128)
        return -128;
    return v;
}

static void LogAxisSample(const char* stage, const ControllerState& st, usercmd_s* cmd)
{
    static DWORD lastLog = 0;
    DWORD now = GetTickCount();
    bool active = (st.lx < -0.20f || st.lx > 0.20f || st.ly < -0.20f || st.ly > 0.20f ||
                   st.rx < -0.20f || st.rx > 0.20f || st.ry < -0.20f || st.ry > 0.20f ||
                   st.lt > 0.20f || st.rt > 0.20f || st.a || st.b || st.x || st.y ||
                   st.back || st.start || st.leftStick || st.rightStick || st.leftShoulder ||
                   st.rightShoulder || st.dpadUp || st.dpadDown || st.dpadLeft || st.dpadRight ||
                   (st.gyroValid && (st.gyro[0] < -g_gyroDeadzone || st.gyro[0] > g_gyroDeadzone ||
                                     st.gyro[1] < -g_gyroDeadzone || st.gyro[1] > g_gyroDeadzone ||
                                     st.gyro[2] < -g_gyroDeadzone || st.gyro[2] > g_gyroDeadzone)));
    if (!active || now - lastLog < 1000)
        return;

    lastLog = now;
    EnginePrint("%s src=%s lx=%.2f ly=%.2f rx=%.2f ry=%.2f lt=%.2f rt=%.2f gyro=%d g=(%.3f %.3f %.3f) cmd=%p fm=%d rm=%d buttons=0x%08X",
        stage, st.source ? st.source : "none", st.lx, st.ly, st.rx, st.ry, st.lt, st.rt,
        st.gyroValid ? 1 : 0, st.gyro[0], st.gyro[1], st.gyro[2],
        cmd, cmd ? (int)cmd->forwardmove : 0, cmd ? (int)cmd->rightmove : 0, cmd ? (unsigned)cmd->buttons : 0);
}

static bool EnsureControllerReady(ControllerState* st)
{
    if (!g_enableGameplay || !st)
        return false;

    memset(st, 0, sizeof(*st));
    return ReadControllerState(st);
}

static void AddMouseAccumulatorDelta(int dx, int dy)
{
    if (!g_addr.mouseDx || !g_addr.mouseDy || !g_addr.mouseIndex)
        return;

    int idx = (*(int*)g_addr.mouseIndex) & 1;
    int* mx = (int*)(g_addr.mouseDx + idx * 4);
    int* my = (int*)(g_addr.mouseDy + idx * 4);
    *mx += dx;
    *my += dy;
}

static float ApplyFloatDeadzone(float v, float deadzone)
{
    if (v > -deadzone && v < deadzone)
        return 0.0f;
    return v;
}

static void ApplyGyroLook(const ControllerState& st, float* view, float dt)
{
    if (!g_enableGyro || !st.gyroValid || !view)
        return;

    if (g_gyroAdsOnly && st.lt <= 0.20f)
        return;

    int yawAxis = g_gyroUseRollForYaw ? 2 : g_gyroYawAxis;
    int pitchAxis = g_gyroPitchAxis;

    float yawRad = ApplyFloatDeadzone(st.gyro[yawAxis], g_gyroDeadzone);
    float pitchRad = ApplyFloatDeadzone(st.gyro[pitchAxis], g_gyroDeadzone);

    if (g_gyroInvertYaw)
        yawRad = -yawRad;
    if (g_gyroInvertPitch)
        pitchRad = -pitchRad;

    const float radToDeg = 57.29577951308232f;
    float yawDegPerSec = yawRad * radToDeg * g_gyroYawScale;
    float pitchDegPerSec = pitchRad * radToDeg * g_gyroPitchScale;

    if (g_gyroSmoothing > 0.0f)
    {
        g_gyroFilteredYaw = g_gyroFilteredYaw * g_gyroSmoothing + yawDegPerSec * (1.0f - g_gyroSmoothing);
        g_gyroFilteredPitch = g_gyroFilteredPitch * g_gyroSmoothing + pitchDegPerSec * (1.0f - g_gyroSmoothing);
        yawDegPerSec = g_gyroFilteredYaw;
        pitchDegPerSec = g_gyroFilteredPitch;
    }

    view[1] += yawDegPerSec * dt;
    view[0] -= pitchDegPerSec * dt;
}

static void ApplyDirectViewLook(const ControllerState& st)
{
    if (!g_enableDirectViewLook || !g_addr.viewangles)
        return;

    if (st.rx == 0.0f && st.ry == 0.0f && !st.gyroValid)
        return;

    int frameMsec = 16;
    if (g_addr.frameMsec)
    {
        int maybe = *(int*)g_addr.frameMsec;
        if (maybe > 0 && maybe < 250)
            frameMsec = maybe;
    }

    float dt = (float)frameMsec * 0.001f;
    float* view = (float*)g_addr.viewangles;

    float rx = g_invertLookX ? -st.rx : st.rx;
    float ry = g_invertLookY ? -st.ry : st.ry;

    if (rx != 0.0f || ry != 0.0f)
    {
        view[1] += rx * g_directLookDegreesPerSecondYaw * dt;
        view[0] -= ry * g_directLookDegreesPerSecondPitch * dt;
    }

    ApplyGyroLook(st, view, dt);

    if (view[0] > 89.0f)
        view[0] = 89.0f;
    if (view[0] < -89.0f)
        view[0] = -89.0f;
}

extern "C" void __cdecl ApplyControllerMouseMovePre(usercmd_s* cmd)
{
    ControllerState st;
    if (!EnsureControllerReady(&st))
        return;

    if (g_enableMouseDeltaLook && (st.rx != 0.0f || st.ry != 0.0f))
    {
        float rx = g_invertLookX ? -st.rx : st.rx;
        float ry = g_invertLookY ? -st.ry : st.ry;
        int dx = (int)(rx * g_mouseLookPixelsPerFrame);
        int dy = (int)(-ry * g_mouseLookPixelsPerFrame);
        if (dx != 0 || dy != 0)
            AddMouseAccumulatorDelta(dx, dy);
    }

    LogAxisSample("pre", st, cmd);
}

static void ApplyControllerToCommandPost(usercmd_s* cmd)
{
    ControllerState st;
    if (!EnsureControllerReady(&st) || !cmd)
        return;

    ApplyDirectViewLook(st);

    if (g_enableDirectCmdMove)
    {
        int addForward = StickToMove(st.ly);
        int addRight = StickToMove(st.lx);

        // Preserve keyboard movement. Do not overwrite CL_KeyMove output when
        // the left stick is neutral. Add only real controller contribution.
        if (addForward != 0)
            cmd->forwardmove = (int8_t)ClampCharInt((int)cmd->forwardmove + addForward);
        if (addRight != 0)
            cmd->rightmove = (int8_t)ClampCharInt((int)cmd->rightmove + addRight);
    }

    if (st.rt > 0.20f || st.rightShoulder)
        cmd->buttons |= 0x000001; // attack
    if (st.lt > 0.20f)
        cmd->buttons |= 0x000800; // ADS
    if (st.leftShoulder)
        cmd->buttons |= 0x000002; // sprint candidate
    if (st.b)
        cmd->buttons |= 0x000200; // crouch candidate
    if (st.leftStick)
        cmd->buttons |= 0x000100; // prone candidate

    LogAxisSample("post", st, cmd);
}

extern "C" void __cdecl ApplyControllerMouseMovePost(usercmd_s* cmd)
{
    // Runs after original CL_MouseMove and before CL_FinishMove.
    ApplyControllerToCommandPost(cmd);
}

// -----------------------------------------------------------------------------
// Key-event synthesis for menu and ordinary binds.
// This is intentionally keyboard-key based instead of modtools BUTTON_A constants;
// it works with existing UI handlers and default bindings.
// -----------------------------------------------------------------------------
typedef void (__cdecl *CL_KeyEvent_t)(int localClientNum, int key, int down, uint32_t time);

struct SynthKey
{
    int key;
    bool down;
    DWORD nextRepeat;
};

static SynthKey g_keys[16] = {};

static bool IsUiMode()
{
    if (!g_addr.keycatcher)
        return false;
    int catchers = *(int*)g_addr.keycatcher;
    return (catchers & (KEYCATCH_CONSOLE | KEYCATCH_MESSAGE | KEYCATCH_UI)) != 0;
}

static void SendKey(int key, int down)
{
    if (!g_addr.clKeyEvent)
        return;
    CL_KeyEvent_t CL_KeyEvent = (CL_KeyEvent_t)g_addr.clKeyEvent;
    CL_KeyEvent(0, key, down, GetTickCount());
}

static void UpdateSynthKey(int slot, int key, bool pressed, bool repeat)
{
    DWORD now = GetTickCount();
    SynthKey& s = g_keys[slot];
    if (s.key != key)
    {
        s.key = key;
        s.down = false;
        s.nextRepeat = 0;
    }

    if (pressed)
    {
        if (!s.down)
        {
            SendKey(key, 1);
            s.down = true;
            s.nextRepeat = now + 300;
        }
        else if (repeat && now >= s.nextRepeat)
        {
            SendKey(key, 1);
            s.nextRepeat = now + 90;
        }
    }
    else if (s.down)
    {
        SendKey(key, 0);
        s.down = false;
        s.nextRepeat = 0;
    }
}

extern "C" void __cdecl ControllerFrame(void)
{
    if (!g_enableMenuKeys || !g_addr.clKeyEvent)
        return;

    ControllerState st;
    memset(&st, 0, sizeof(st));
    if (!ReadControllerState(&st))
        return;

    bool ui = IsUiMode();

    // Start always toggles menu via Escape.
    UpdateSynthKey(0, K_ESCAPE, st.start, false);

    if (ui)
    {
        UpdateSynthKey(1, K_ENTER,      st.a, false);
        UpdateSynthKey(2, K_ESCAPE,     st.b, false);
        UpdateSynthKey(3, K_UPARROW,    st.dpadUp    || st.ly >  0.45f, true);
        UpdateSynthKey(4, K_DOWNARROW,  st.dpadDown  || st.ly < -0.45f, true);
        UpdateSynthKey(5, K_LEFTARROW,  st.dpadLeft  || st.lx < -0.45f, true);
        UpdateSynthKey(6, K_RIGHTARROW, st.dpadRight || st.lx >  0.45f, true);

        UpdateSynthKey(7, K_SPACE, false, false);
        UpdateSynthKey(8, 'r', false, false);
        UpdateSynthKey(9, K_MWHEELDOWN, false, false);
        UpdateSynthKey(10, K_TAB, false, false);
    }
    else
    {
        // Release UI-only synth slots outside UI. Do not synthesize W/A/S/D in
        // gameplay: that can clear real keyboard state inside CL_KeyMove.
        UpdateSynthKey(1, K_ENTER, false, false);
        UpdateSynthKey(2, K_ESCAPE, false, false);
        UpdateSynthKey(3, K_UPARROW, false, false);
        UpdateSynthKey(4, K_DOWNARROW, false, false);
        UpdateSynthKey(5, K_LEFTARROW, false, false);
        UpdateSynthKey(6, K_RIGHTARROW, false, false);

        UpdateSynthKey(7, K_SPACE,      st.a, false);
        UpdateSynthKey(8, 'r',          st.x, false);
        UpdateSynthKey(9, K_MWHEELDOWN, st.y, false);
        UpdateSynthKey(10, K_TAB,       st.back, false);
    }
}

// -----------------------------------------------------------------------------
// Init thread. Do not do SDL or patch work under loader lock.
// -----------------------------------------------------------------------------
static DWORD WINAPI InitThread(LPVOID)
{
    InitLog();
    Log("iw3 controller mss32 proxy loaded");
    LoadConfig();

    HMODULE exe = GetModuleHandleA(nullptr);
    Log("main module base: %p", exe);

    ResolveGameAddresses();
    InitSDL();
    InitXInput();

    Log("input backends: SDL=%d SDLgyroAvail=%d SDLgyroEnabled=%d XInput=%d", g_sdlReady ? 1 : 0, g_sdlGyroAvailable ? 1 : 0, g_sdlGyroEnabled ? 1 : 0, g_xinputReady ? 1 : 0);
    EnginePrint("controller proxy %s active: SDL=%d gyro=%d XInput=%d", CONTROLLER_PROXY_VERSION, g_sdlReady ? 1 : 0, g_sdlGyroEnabled ? 1 : 0, g_xinputReady ? 1 : 0);

    if (g_enableGameplay && g_addr.clMouseMove)
    {
        if (InstallCLMouseMoveHook())
            Log("CL_MouseMove controller hook active");
    }

    // CL_CreateCmd late hook is intentionally not installed by default. It is
    // after CL_FinishMove, so it is too late for reliable local movement/look.

    if (g_enableMenuKeys && g_addr.inMouseMove && g_addr.clKeyEvent)
    {
        if (InstallMouseMoveHook())
            Log("menu/key controller hook active");
    }

    return 0;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_self = hinst;
        DisableThreadLibraryCalls(hinst);
        HANDLE thread = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr);
        if (thread)
            CloseHandle(thread);
    }
    return TRUE;
}
