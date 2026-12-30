/**
 ** Supermodel
 ** A Sega Model Series Arcade Emulator.
 ** Copyright 2003-2026 The Supermodel Team
 **
 ** This file is part of Supermodel.
 **
 ** Supermodel is free software: you can redistribute it and/or modify it under
 ** the terms of the GNU General Public License as published by the Free
 ** Software Foundation, either version 3 of the License, or (at your option)
 ** any later version.
 **
 ** Supermodel is distributed in the hope that it will be useful, but WITHOUT
 ** ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 ** FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 ** more details.
 **
 ** You should have received a copy of the GNU General Public License along
 ** with Supermodel.  If not, see <http://www.gnu.org/licenses/>.
 **/

/*
 * Main.cpp
 *
 * Main program driver for the SDL port.
 *
 * Bugs and Issues to Address
 * --------------------------
 * - -gfx-state crashes when ENABLE_DEBUGGER is also enabled:
 *
 *    #0  0x00007ff6586392a0 in CSoundBoard::GetDSB (this=0x1128) at Src/Model3/SoundBoard.cpp:552
 *    #1  0x00007ff6587072cf in Debugger::CSupermodelDebugger::CreateDSBCPUDebug (model3=0x0) at Src/Debugger/SupermodelDebugger.cpp:269
 *    #2  0x00007ff6587076e9 in Debugger::CSupermodelDebugger::AddCPUs (this=0x185da75df40) at Src/Debugger/SupermodelDebugger.cpp:361
 *    #3  0x00007ff6586f91a6 in Debugger::CDebugger::Attach (this=0x185da75df40) at Src/Debugger/Debugger.cpp:263
 *    #4  0x00007ff658705312 in Debugger::CConsoleDebugger::Attach (this=0x185da75df40) at Src/Debugger/ConsoleDebugger.cpp:2707
 *    #5  0x00007ff65862c6fc in Supermodel (game=..., rom_set=0x6cc8dff0e0, Model3=0x185da7598d0, Inputs=0x185da752590, Outputs=0x0, Debugger=std::shared_ptr<Debugger::CDebugger> (use count 3, weak count 0) = {...})
 *        at Src/OSD/SDL/Main.cpp:978
 *    #6  0x00007ff658634ba3 in SDL_main (argc=3, argv=0x185da4e68a0) at Src/OSD/SDL/Main.cpp:2056
 *    #7  0x00007ff658720141 in main_getcmdline ()
 *    #8  0x00007ff6585b13b1 in __tmainCRTStartup () at C:/M/mingw-w64-crt-git/src/mingw-w64/mingw-w64-crt/crt/crtexe.c:321
 *    #9  0x00007ff6585b14e6 in mainCRTStartup () at C:/M/mingw-w64-crt-git/src/mingw-w64/mingw-w64-crt/crt/crtexe.c:202
 * - Need to address all the stale TO-DOs below and clear them out :)
 *
 * To Do Before Next Release
 * -------------------------
 * - Thoroughly test config system (do overrides work as expected? XInput
 *   force settings?)
 * - Remove all occurrences of "using namespace std" from Nik's code.
 * - Standardize variable naming (recently introduced vars_like_this should be
 *   converted back to varsLikeThis).
 * - Update save state file revision (strings > 1024 chars are now supported).
 * - Fix BlockFile.cpp to use fstream!
 * - Check to make sure save states use explicitly-sized types for 32/64-bit
 *   compatibility (i.e., size_t, int, etc. not allowed).
 * - Make sure quitting while paused works.
 * - Add UI keys for balance setting?
 * - 5.1 audio support?
 *
 * Compile-Time Options
 * --------------------
 * - SUPERMODEL_WIN32: Define this if compiling on Windows.
 * - SUPERMODEL_OSX: Define this if compiling on Mac OS X.
 * - SUPERMODEL_DEBUGGER: Enable the debugger.
 * - DEBUG: Debug mode (use with caution, produces large logs of game behavior)
 */

#include <new>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>
#include <algorithm>
#include <GL/glew.h>

#ifdef SUPERMODEL_WIN32
#include "DirectInputSystem.h"
#include "WinOutputs.h"
#endif
#include "NetOutputs.h"

#include "Supermodel.h"
#include "Util/Format.h"
#include "Util/NewConfig.h"
#include "Util/ConfigBuilders.h"
#include "OSD/FileSystemPath.h"
#include "RomPatches.h"
#include "GameLoader.h"
#include "DATFile.h"
#include "SDLInputSystem.h"
#include "SDLIncludes.h"
#include "Debugger/SupermodelDebugger.h"
#ifndef SUPERMODEL_OSX
#include "Graphics/Legacy3D/Legacy3D.h"
#endif
#include "Graphics/New3D/New3D.h"
#include "Model3/IEmulator.h"
#include "Model3/Model3.h"
#include "Pro1000/Pro1000.h"
#include "Network/NetServer.h"
#include "NetAuto.h"
#include "Graphics/Pro1000Render2D.h"
#include "Model1/Model1.h"
#include "Model2/Model2.h"
#include "System32/System32.h"
#include "NamcoSystem22/NamcoSystem22.h"
#include "NamcoSystem21/NamcoSystem21.h"
#include "NamcoSystem21/NamcoSystem21WinRun.h"
#include "NamcoSystem23/NamcoSystem23.h"
#include "Graphics/Model1Render.h"
#include "Graphics/System32Render.h"
#include "Graphics/NamcoSystem22Render.h"
#include "Graphics/NamcoSystem21Render.h"
#include "Graphics/NamcoSystem23Render.h"
#include "Graphics/IRender2D.h"
#include "OSD/Audio.h"
#include "OSD/ConsoleInput.h"
#include "OSD/RefreshRate.h"
#include "Graphics/New3D/VBO.h"
#include "Graphics/SuperAA.h"
#include "Sound/MPEG/MpegAudio.h"

#include <iostream>
#include "Util/BMPFile.h"

#include "Crosshair.h"
#include "Agent.h"
#include "TelemetryServer.h"
#include "ScoreSync.h"
#include "OSD/ConfigFile.h"
#include "Gui.h"
#include "GameMenu.h"
#include "Graphics/AspectRatio.h"
#include <fstream>
#include <sstream>

#ifdef SUPERMODEL_WIN32
/*
 * On a computer with two GPUs (most gaming laptops), the drivers run a program on the integrated one unless it asks
 * for the other: these exports ask for the high performance GPU, to NVIDIA's Optimus and AMD's PowerXpress drivers,
 * which look them up in the executable when it starts. A choice made in Windows' graphics settings still wins; it is
 * also the only way to an Intel discrete GPU (Arc), Intel having no such export.
 */
extern "C"
{
  __declspec(dllexport) unsigned long NvOptimusEnablement = 1;
  __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif


/******************************************************************************
 Global Run-time Config
******************************************************************************/

// The windows' titles start with it: this branch's name and the build's version (the release package's)
static const std::string s_windowTitle = "Supermodel FFB Edition " + SupermodelVersion();

// In the write directory when one is set (ResolveWriteDirectory)
static std::string s_configFilePath = Util::Format() << FileSystemPath::GetPath(FileSystemPath::Config) << "Supermodel.ini";
static std::string s_gameXMLFilePath = Util::Format() << FileSystemPath::GetPath(FileSystemPath::Config) << "Games.xml";
static std::string s_gameXMLOverlayPath = Util::Format() << FileSystemPath::GetPath(FileSystemPath::Config) << "Overlays";
static std::string s_musicXMLFilePath = Util::Format() << FileSystemPath::GetPath(FileSystemPath::Config) << "Music.xml";
static std::string s_logFilePath = Util::Format() << FileSystemPath::GetPath(FileSystemPath::Log) << "Supermodel.log";
// The settings file read: the common one above, or the game's own (<game>.ini beside it), which s_configFilePath then
// names (with a write directory, there even when it was read from the usual place)
static std::string s_settingsReadFrom;
static std::vector<std::string> s_appliedRomPatches;   // the ROM patches the game's ROMs loaded with
static std::vector<std::string> s_romPatchErrors;      // those turned on but not applied, and why
static std::string s_romZip;                            // the zip file the game loaded from
static Util::Config::Node s_commandLineConfig("Global"); // the command line's settings (the ROM patches' too)

// A game's setting before its settings are layered (a ROM patch's, which applies as its ROMs load): the command line's,
// else its own settings file's (<game>.ini), else its section of Supermodel.ini's
static std::string EarlyGameSetting(const Util::Config::Node &fileConfig, const Util::Config::Node &cmdLine,
                                    const std::string &game, const std::string &key)
{
  if (const Util::Config::Node *node = cmdLine.TryGet(key); node && node->Exists())
    return node->ValueAs<std::string>();
  std::error_code ec;
  std::string gameSettings = FileSystemPath::GetReadPath(FileSystemPath::Config, game + ".ini");
  if (std::filesystem::exists(gameSettings, ec))
  {
    Util::Config::Node gameConfig("Global");
    Util::Config::FromINIFile(&gameConfig, gameSettings);
    if (const Util::Config::Node *section = gameConfig.TryGet(game))
      if (const Util::Config::Node *node = section->TryGet(key); node && node->Exists())
        return node->ValueAs<std::string>();
    if (const Util::Config::Node *node = gameConfig.TryGet(key); node && node->Exists())
      return node->ValueAs<std::string>();
  }
  if (const Util::Config::Node *section = fileConfig.TryGet(game))
    if (const Util::Config::Node *node = section->TryGet(key); node && node->Exists())
      return node->ValueAs<std::string>();
  return "";
}
static bool s_gameSettingsFile = false;   // <game>.ini exists: this game's differences from the common settings
static std::string s_gameSettingsPath;    // where it is written (beside the common file)
// The settings without <game>.ini: the defaults, the common file, its section for the game, the command line (as text,
// a copy: what this game's own file is compared with)
static std::map<std::string, std::string> s_commonValues;
// A write directory that cannot be written (ResolveWriteDirectory): why, logged once the log is open; the directory,
// shown over the game when it starts; and the settings file read instead of its copy there, the usual one (empty: the
// settings are read from s_configFilePath)
static std::string s_writeDirError;
static std::string s_writeDirUnusable;
static std::string s_settingsToRead;

static const std::string &SettingsFileToRead()
{
  return s_settingsToRead.empty() ? s_configFilePath : s_settingsToRead;
}

static Util::Config::Node s_runtime_config("Global");

// --- ROM patches (RomPatches.h)

std::string RomPatchFolder(const std::string &game)
{
  return FileSystemPath::GetPath(FileSystemPath::Assets) + "Patches/" + game;
}

std::string PatchedRomFolder(const std::string &game)
{
  return FileSystemPath::GetWritePath(FileSystemPath::Log) + "PatchedROMs/" + game;
}

// The game's ROM patches as its settings turn them on (read before the settings are layered: they apply as the ROMs
// load); nullptr when none is on
static std::shared_ptr<RomPatches::Patcher> MakeRomPatcher(const Util::Config::Node &fileConfig, const Util::Config::Node &cmdLine,
                                                           const std::string &game)
{
  std::vector<RomPatches::Patch> patches = RomPatches::Read(RomPatchFolder(game));
  if (patches.empty())
    return nullptr;
  FileSystemPath::SetGame(game);   // its settings file's place, with a write directory
  auto patcher = std::make_shared<RomPatches::Patcher>(patches, [&](const std::string &key)
  {
    return EarlyGameSetting(fileConfig, cmdLine, game, key);
  });
  return patcher->Empty() && patcher->Errors().empty() ? nullptr : patcher;
}

// The game's ROM files its patches change, written patched to PatchedRomFolder (the ROMs loaded again, as the game
// loads them, its patches as its settings files have them)
bool DumpPatchedROMs(const std::string &zip, const std::string &game, std::string *message)
{
  Util::Config::Node fileConfig("Global");
  const Util::Config::Node &cmdLine = s_commandLineConfig;
  Util::Config::FromINIFile(&fileConfig, SettingsFileToRead());
  const Util::Config::Node *xmlNode = s_runtime_config.TryGet("GameXMLFile");
  std::string xml = xmlNode && xmlNode->Exists() ? xmlNode->ValueAs<std::string>() : s_gameXMLFilePath;
  std::string folder = PatchedRomFolder(game);
  GameLoader loader(xml);
  loader.SetRomPatcher([&](const std::string &gameName)
  {
    auto patcher = MakeRomPatcher(fileConfig, cmdLine, gameName);
    if (patcher)
      patcher->SetDumpFolder(folder);
    return patcher;
  });
  loader.SetGameSetting([&](const std::string &gameName, const std::string &key)
  {
    return EarlyGameSetting(fileConfig, cmdLine, gameName, key);
  });
  Game loaded;
  ROMSet romSet;
  bool error = loader.Load(&loaded, &romSet, zip, game);
  auto patcher = loader.RomPatcher();
  if (error)
    *message = "Unable to load " + game + " from " + zip;
  else if (!patcher || patcher->Applied().empty())
    *message = "No ROM patch of " + game + " is on" + (patcher && !patcher->Errors().empty() ? ": " + patcher->Errors().front() : std::string());
  else
  {
    *message = std::to_string(patcher->Dumped().size()) + " patched files written to " + folder;
    if (!patcher->Errors().empty())
      *message += " (" + patcher->Errors().front() + ")";
  }
  InfoLog("%s.", message->c_str());
  return !error && patcher && !patcher->Dumped().empty();
}


/******************************************************************************
 Display Management
******************************************************************************/

SDL_Window *s_window = nullptr;

/*
 * Position and size of rectangular region within OpenGL display to render to.
 * Unlike the config tree, these end up containing the actual resolution (and
 * computed offsets within the viewport) that will be rendered based on what
 * was obtained from SDL.
 */
static unsigned  xOffset, yOffset;      // offset of renderer output within OpenGL viewport
static unsigned  xRes, yRes;            // renderer output resolution (can be smaller than GL viewport)
static unsigned  totalXRes, totalYRes;  // total resolution (the whole GL viewport)
static int aaValue = 1;                 // default is 1 which is no aa
static CRTcolor CRTcolors = CRTcolor::None; // default to no gamma/color adaption being done

/*
 * Where the renderers draw: the window as above, or with the AspectRatio
 * setting the image's own frame buffer, which SuperAA then draws in its frame
 * (xOffset... then give the image's rectangle in the window, for the light
 * guns and their crosshairs).
 */
static unsigned s_targetXOffset, s_targetYOffset, s_targetXRes, s_targetYRes, s_targetTotalXRes, s_targetTotalYRes;
static bool s_presentation = false;
static AspectRatio::Layout s_layout;

/*
 * Crosshair stuff
 */
static CCrosshair* s_crosshair = nullptr;

// The scissor box (to clip visible area) in the frame buffer the renderers draw into, the window or SuperAA's; the
// renderers enable the test
static void SetScissor(unsigned xOffset, unsigned yOffset, unsigned xRes, unsigned yRes, unsigned totalXRes, unsigned totalYRes)
{
  UINT32 correction = (UINT32)(((yRes / 384.) * 2.) + 0.5); // due to the 2D layer compensation (2 pixels off)

  glEnable(GL_SCISSOR_TEST);

  if (s_runtime_config["WideScreen"].ValueAsDefault<bool>(false))
  {
    glScissor(0* aaValue, correction* aaValue, totalXRes * aaValue, (totalYRes - (correction * 2)) * aaValue);
  }
  else
  {
    glScissor((xOffset + correction) * aaValue, (yOffset + correction) * aaValue, (xRes - (correction * 2)) * aaValue, (yRes - (correction * 2)) * aaValue);
  }
}

static Result SetGLGeometry(unsigned *xOffsetPtr, unsigned *yOffsetPtr, unsigned *xResPtr, unsigned *yResPtr, unsigned *totalXResPtr, unsigned *totalYResPtr, bool keepAspectRatio)
{
  // What resolution did we actually get?
  int actualWidth;
  int actualHeight;
  SDL_GetWindowSize(s_window, &actualWidth, &actualHeight);
  *totalXResPtr = actualWidth;
  *totalYResPtr = actualHeight;

  // If required, fix the aspect ratio of the resolution that the user passed to match Model 3 ratio
  float xResF = float(*xResPtr);
  float yResF = float(*yResPtr);
  if (keepAspectRatio)
  {
    float model3Ratio = float(496.0/384.0);
    if (yResF < (xResF/model3Ratio))
      xResF = yResF*model3Ratio;
    if (xResF < (yResF*model3Ratio))
      yResF = xResF/model3Ratio;
  }

  // Center the visible area
  *xOffsetPtr = (*xResPtr - (unsigned) xResF)/2;
  *yOffsetPtr = (*yResPtr - (unsigned) yResF)/2;

  // If the desired resolution is smaller than what we got, re-center again
  if (int(*xResPtr) < actualWidth)
    *xOffsetPtr += (actualWidth - *xResPtr)/2;
  if (int(*yResPtr) < actualHeight)
    *yOffsetPtr += (actualHeight - *yResPtr)/2;

  // OpenGL initialization
  glViewport(0,0,*xResPtr,*yResPtr);
  glClearColor(0.0,0.0,0.0,0.0);
  glClearDepth(1.0);
  glDepthFunc(GL_LESS);
  glEnable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);

  // Clear both buffers to ensure a black border
  for (int i = 0; i < 3; i++)
  {
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    SDL_GL_SwapWindow(s_window);
  }

  // Write back resolution parameters
  *xResPtr = (unsigned) xResF;
  *yResPtr = (unsigned) yResF;

  SetScissor(*xOffsetPtr, *yOffsetPtr, *xResPtr, *yResPtr, *totalXResPtr, *totalYResPtr);
  return Result::OKAY;
}

// static void GLAPIENTRY DebugCallback(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* userParam)
// {
//     printf("OGLDebug:: 0x%X: %s\n", id, message);
// }

// In windows with an nvidia card (sorry not tested anything else) you can customise the resolution.
// This also allows you to set a totally custom refresh rate. Apparently you can drive most monitors at
// 57.5fps with no issues. Anyway this code will automatically pick up your custom refresh rate, and set it if it exists.
// If it doesn't exist, then it'll probably just default to 60 or whatever your refresh rate is.
static void SetFullScreenRefreshRate(double refreshRateHz)
{
    if (refreshRateHz > 57.0 && refreshRateHz < 58.0) {

        int display_in_use = 0; /* Only using first display */

        int display_mode_count = SDL_GetNumDisplayModes(display_in_use);
        if (display_mode_count < 1) {
            return;
        }

        for (int i = 0; i < display_mode_count; ++i) {

            SDL_DisplayMode mode;

            if (SDL_GetDisplayMode(display_in_use, i, &mode) != 0) {
                return;
            }

            if (SDL_BITSPERPIXEL(mode.format) >= 24 && (unsigned)mode.w == totalXRes && (unsigned)mode.h == totalYRes) {
                if (mode.refresh_rate == 57 || mode.refresh_rate == 58) {       // nvidia is fairly flexible in what refresh rate windows will show, so we can match either 57 or 58,
                    int result = SDL_SetWindowDisplayMode(s_window, &mode);     // both are totally non standard frequencies and shouldn't be set incorrectly
                    if (result == 0) {
                        printf("Custom fullscreen mode set: %ix%i@%d Hz\n", mode.w, mode.h, mode.refresh_rate);
                    }
                    break;
                }
            }
        }
    }
}

/*
 * CreateGLScreen():
 *
 * Creates an OpenGL display surface of the requested size. xOffset and yOffset
 * are used to return a display surface offset (for OpenGL viewport commands)
 * because the actual drawing area may need to be adjusted to preserve the
 * Model 3 aspect ratio. The new resolution will be passed back as well -- both
 * the adjusted viewable area resolution and the total resolution.
 *
 * NOTE: keepAspectRatio should always be true. It has not yet been tested with
 * the wide screen hack.
 */
static Result CreateGLScreen(bool coreContext, const std::string &caption, bool focusWindow, unsigned *xOffsetPtr, unsigned *yOffsetPtr, unsigned *xResPtr, unsigned *yResPtr, unsigned *totalXResPtr, unsigned *totalYResPtr, bool keepAspectRatio, bool fullScreen)
{
  GLenum err;

  // Call only once per program session (this is because of issues with
  // DirectInput when the window is destroyed and a new one created). Use
  // ResizeGLScreen() to change resolutions instead.
  if (s_window != nullptr)
  {
    return ErrorLog("Internal error: CreateGLScreen() called more than once");
  }

  // Initialize video subsystem
  if (SDL_Init(SDL_INIT_VIDEO) != 0)
    return ErrorLog("Unable to initialize SDL video subsystem: %s\n", SDL_GetError());

  // Important GL attributes
  SDL_GL_SetAttribute(SDL_GL_RED_SIZE,8);
  SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,8);
  SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,8);
  if(s_runtime_config["New3DEngine"].ValueAsDefault<bool>(true))
  {
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,0);
  }
  else
  {
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE,8);
  }
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);

  if (coreContext) {
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  }

  // Set video mode
  s_window = SDL_CreateWindow(caption.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, *xResPtr, *yResPtr, SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | Agent::WindowFlags() | (fullScreen ? SDL_WINDOW_FULLSCREEN : 0));
  if (nullptr == s_window)
  {
    ErrorLog("Unable to create an OpenGL display: %s\n", SDL_GetError());
    return Result::FAIL;
  }

  if (focusWindow)
  {
    SDL_RaiseWindow(s_window);
  }

  // Create OpenGL context
  SDL_GLContext context = SDL_GL_CreateContext(s_window);
  if (nullptr == context)
  {
    ErrorLog("Unable to create OpenGL context: %s\n", SDL_GetError());
    return Result::FAIL;
  }

  // Set vsync
  SDL_GL_SetSwapInterval(s_runtime_config["VSync"].ValueAsDefault<bool>(false) ? 1 : 0);

  // Set the context as the current window context
  SDL_GL_MakeCurrent(s_window, context);

  // Initialize GLEW, allowing us to use features beyond OpenGL 1.2
  err = glewInit();
#ifdef GLEW_ERROR_NO_GLX_DISPLAY
  // Wayland: SDL's context is EGL, so there's no GLX display. GLEW has loaded
  // the GL functions by then and fails only on its GLX extensions, unused here.
  if (GLEW_ERROR_NO_GLX_DISPLAY == err)
    err = GLEW_OK;
#endif
  if (GLEW_OK != err)
  {
    ErrorLog("OpenGL initialization failed: %s\n", glewGetErrorString(err));
    return Result::FAIL;
  }

  // print some basic GPU info
  GLint profile = 0;
  glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);

  printf("GPU info: %s ", glGetString(GL_VERSION));

  if (profile & GL_CONTEXT_CORE_PROFILE_BIT) {
      printf("(core profile)");
  }

  if (profile & GL_CONTEXT_COMPATIBILITY_PROFILE_BIT) {
      printf("(compatibility profile)");
  }

  printf("\n\n");

  //glDebugMessageCallback(DebugCallback, NULL);
  //glDebugMessageControl(GL_DONT_CARE,GL_DONT_CARE,GL_DONT_CARE, 0, 0, GL_TRUE);
  //glEnable(GL_DEBUG_OUTPUT);

  return SetGLGeometry(xOffsetPtr, yOffsetPtr, xResPtr, yResPtr, totalXResPtr, totalYResPtr, keepAspectRatio);
}

static void DestroyGLScreen()
{
  if (s_window != nullptr)
  {
    SDL_GL_DeleteContext(SDL_GL_GetCurrentContext());
    SDL_DestroyWindow(s_window);
  }
}

// The window's full screen flags: with FullScreen, a video mode change, or with BorderlessFullScreen a borderless window
// covering the screen at the desktop's resolution; none in a window
static Uint32 FullScreenFlags()
{
  if (!s_runtime_config["FullScreen"].ValueAs<bool>())
    return 0;
  return s_runtime_config["BorderlessFullScreen"].ValueAsDefault<bool>(false) ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_FULLSCREEN;
}

// The mouse pointer over the window during a game: hidden in full screen, and in any display mode with HideCursor
// (linuxloader's HIDE_CURSOR). The in-game menu shows it while it is open
static bool MouseVisible()
{
  return !s_runtime_config["FullScreen"].ValueAs<bool>() && !s_runtime_config["HideCursor"].ValueAsDefault<bool>(true);
}

static Result ResizeGLScreen(unsigned *xOffsetPtr, unsigned *yOffsetPtr, unsigned *xResPtr, unsigned *yResPtr, unsigned *totalXResPtr, unsigned *totalYResPtr, bool keepAspectRatio, Uint32 fullScreenFlags)
{
  // Set full screen mode
  if (SDL_SetWindowFullscreen(s_window, fullScreenFlags) < 0)
  {
    ErrorLog("Unable to enter %s mode: %s\n", fullScreenFlags == SDL_WINDOW_FULLSCREEN_DESKTOP ? "borderless fullscreen" : fullScreenFlags ? "fullscreen" : "windowed", SDL_GetError());
    return Result::FAIL;
  }

  // A window's edges can be dragged with the mouse to resize it (see the main loop); not a window without borders
  // (BorderlessWindow), nor the agent's
  if (!fullScreenFlags)
    SDL_SetWindowResizable(s_window, !s_runtime_config["BorderlessWindow"].ValueAs<bool>() && !Agent::Enabled() ? SDL_TRUE : SDL_FALSE);

  // Borderless full screen: the image at the desktop's resolution, whatever the resolution asked for
  if (fullScreenFlags == SDL_WINDOW_FULLSCREEN_DESKTOP)
  {
    SDL_DisplayMode desktop;
    if (SDL_GetDesktopDisplayMode(SDL_GetWindowDisplayIndex(s_window), &desktop) == 0)
    {
      *xResPtr = desktop.w;
      *yResPtr = desktop.h;
    }
  }

  return SetGLGeometry(xOffsetPtr, yOffsetPtr, xResPtr, yResPtr, totalXResPtr, totalYResPtr, keepAspectRatio);
}

/*
 * PrintGLInfo():
 *
 * Queries and prints OpenGL information. A full list of extensions can
 * optionally be printed.
 */
static void PrintGLInfo(bool createScreen, bool infoLog, bool printExtensions)
{
  unsigned xOffset, yOffset, xRes=496, yRes=384, totalXRes, totalYRes;
  if (createScreen)
  {
    if (Result::OKAY != CreateGLScreen(s_runtime_config["New3DEngine"].ValueAs<bool>(), s_windowTitle + " - Querying OpenGL Information...", false, &xOffset, &yOffset, &xRes, &yRes, &totalXRes, &totalYRes, false, false))
    {
      ErrorLog("Unable to query OpenGL.\n");
      return;
    }
  }

  GLint value;
  if (infoLog)  InfoLog("OpenGL information:");
  else             puts("OpenGL information:\n");
  const GLubyte *str = glGetString(GL_VENDOR);
  if (infoLog)  InfoLog("  Vendor                   : %s", str);
  else           printf("  Vendor                   : %s\n", str);
  str = glGetString(GL_RENDERER);
  if (infoLog)  InfoLog("  Renderer                 : %s", str);
  else           printf("  Renderer                 : %s\n", str);
  str = glGetString(GL_VERSION);
  if (infoLog)  InfoLog("  Version                  : %s", str);
  else           printf("  Version                  : %s\n", str);
  str = glGetString(GL_SHADING_LANGUAGE_VERSION);
  if (infoLog)  InfoLog("  Shading Language Version : %s", str);
  else           printf("  Shading Language Version : %s\n", str);
  glGetIntegerv(GL_MAX_ELEMENTS_VERTICES, &value);
  if (infoLog)  InfoLog("  Maximum Vertex Array Size: %d vertices", value);
  else           printf("  Maximum Vertex Array Size: %d vertices\n", value);
  glGetIntegerv(GL_MAX_TEXTURE_SIZE, &value);
  if (infoLog)  InfoLog("  Maximum Texture Size     : %d texels", value);
  else           printf("  Maximum Texture Size     : %d texels\n", value);
  glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &value);
  if (infoLog)  InfoLog("  Maximum Vertex Attributes: %d", value);
  else           printf("  Maximum Vertex Attributes: %d\n", value);
  glGetIntegerv(GL_MAX_VERTEX_UNIFORM_COMPONENTS, &value);
  if (infoLog)  InfoLog("  Maximum Vertex Uniforms  : %d", value);
  else           printf("  Maximum Vertex Uniforms  : %d\n", value);
  glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &value);
  if (infoLog)  InfoLog("  Maximum Texture Img Units: %d", value);
  else           printf("  Maximum Texture Img Units: %d\n", value);
  if (printExtensions)
  {
    str = glGetString(GL_EXTENSIONS);
    char *strLocal = (char *) malloc((strlen((char *) str)+1)*sizeof(char));
    if (NULL == strLocal)
    {
      if (infoLog)  InfoLog("  Supported Extensions     : %s", str);
      else           printf("  Supported Extensions     : %s\n", str);
    }
    else
    {
      strcpy(strLocal, (char *) str);
      if (infoLog)  InfoLog("  Supported Extensions     : %s", (strLocal = strtok(strLocal, " \t\n")));
      else           printf("  Supported Extensions     : %s\n", (strLocal = strtok(strLocal, " \t\n")));
      char* strLocalTmp = strLocal;
      while ((strLocalTmp = strtok(NULL, " \t\n")) != NULL)
      {
        if (infoLog)  InfoLog("                             %s", strLocalTmp);
        else           printf("                             %s\n", strLocalTmp);
      }
    }
    free(strLocal);
  }
  if (infoLog)  InfoLog("");
  else      printf("\n");
}

#ifdef DEBUG
static void PrintBAT(unsigned regu, unsigned regl)
{
  uint32_t batu = ppc_read_spr(regu);
  uint32_t batl = ppc_read_spr(regl);
  uint32_t bepi = batu >> (31 - 14);
  uint32_t bl = (batu >> (31 - 29)) & 0x7ff;
  bool vs = batu & 2;
  bool vp = batu & 1;
  uint32_t brpn = batl >> (31 - 14);
  uint32_t wimg = (batl >> (31 - 28)) & 0xf;
  uint32_t pp = batl & 3;
  uint32_t size = (bl + 1) * 128 * 1024;
  uint32_t ea_base = bepi << (31 - 14);
  uint32_t ea_limit = ea_base + size - 1;
  uint32_t pa_base = brpn << (31 - 14);
  uint32_t pa_limit = pa_base + size - 1;
  printf("%08X-%08X -> %08X-%08X ", ea_base, ea_limit, pa_base, pa_limit);
  printf("%c%c%c%c ", (wimg&8)?'W':'-', (wimg&4)?'I':'-', (wimg&2)?'M':'-', (wimg&1)?'G':'-');
  printf("PP=");
  if (pp == 0)
    printf("NA");
  else if (pp == 2)
    printf("RW");
  else
    printf("RO");
  printf(" Vs=%d Vp=%d", vs, vp);
}
#endif

#ifdef DEBUG
static void DumpPPCRegisters(IBus *bus)
{
  for (int i = 0; i < 32; i += 4)
  {
    printf("R%d=%08X\tR%d=%08X\tR%d=%08X\tR%d=%08X\n",
           i + 0, ppc_get_gpr(i + 0),
           i + 1, ppc_get_gpr(i + 1),
           i + 2, ppc_get_gpr(i + 2),
           i + 3, ppc_get_gpr(i + 3));
  }
  printf("PC =%08X\n", ppc_get_pc());
  printf("LR =%08X\n", ppc_get_lr());
  printf("DBAT0U=%08X\tIBAT0U=%08X\n", ppc_read_spr(SPR603E_DBAT0U), ppc_read_spr(SPR603E_IBAT0U));
  printf("DBAT0L=%08X\tIBAT0L=%08X\n", ppc_read_spr(SPR603E_DBAT0L), ppc_read_spr(SPR603E_IBAT0L));
  printf("DBAT1U=%08X\tIBAT1U=%08X\n", ppc_read_spr(SPR603E_DBAT1U), ppc_read_spr(SPR603E_IBAT1U));
  printf("DBAT1L=%08X\tIBAT1L=%08X\n", ppc_read_spr(SPR603E_DBAT1L), ppc_read_spr(SPR603E_IBAT1L));
  printf("DBAT2U=%08X\tIBAT2U=%08X\n", ppc_read_spr(SPR603E_DBAT2U), ppc_read_spr(SPR603E_IBAT2U));
  printf("DBAT2L=%08X\tIBAT2L=%08X\n", ppc_read_spr(SPR603E_DBAT2L), ppc_read_spr(SPR603E_IBAT2L));
  printf("DBAT3U=%08X\tIBAT3U=%08X\n", ppc_read_spr(SPR603E_DBAT3U), ppc_read_spr(SPR603E_IBAT3U));
  printf("DBAT3L=%08X\tIBAT3L=%08X\n", ppc_read_spr(SPR603E_DBAT3L), ppc_read_spr(SPR603E_IBAT3L));
  for (int i = 0; i < 10; i++)
    printf("SR%d =%08X VSID=%06X\n", i, ppc_read_sr(i), ppc_read_sr(i) & 0x00ffffff);
  for (int i = 10; i < 16; i++)
    printf("SR%d=%08X VSID=%06X\n", i, ppc_read_sr(i), ppc_read_sr(i) & 0x00ffffff);
  printf("SDR1=%08X\n", ppc_read_spr(SPR603E_SDR1));
  printf("\n");
  printf("DBAT0: "); PrintBAT(SPR603E_DBAT0U, SPR603E_DBAT0L); printf("\n");
  printf("DBAT1: "); PrintBAT(SPR603E_DBAT1U, SPR603E_DBAT1L); printf("\n");
  printf("DBAT2: "); PrintBAT(SPR603E_DBAT2U, SPR603E_DBAT2L); printf("\n");
  printf("DBAT3: "); PrintBAT(SPR603E_DBAT3U, SPR603E_DBAT3L); printf("\n");
  printf("IBAT0: "); PrintBAT(SPR603E_IBAT0U, SPR603E_IBAT0L); printf("\n");
  printf("IBAT1: "); PrintBAT(SPR603E_IBAT1U, SPR603E_IBAT1L); printf("\n");
  printf("IBAT2: "); PrintBAT(SPR603E_IBAT2U, SPR603E_IBAT2L); printf("\n");
  printf("IBAT3: "); PrintBAT(SPR603E_IBAT3U, SPR603E_IBAT3L); printf("\n");
  printf("\n");
  /*
  printf("First PTEG:\n");
  uint32_t ptab = ppc_read_spr(SPR603E_SDR1) & 0xffff0000;
  for (int i = 0; i < 65536/8; i++)
  {
    uint64_t pte = bus->Read64(ptab + i*8);
    uint32_t vsid = (pte >> (32 + (31 - 24))) & 0x00ffffff;
    uint32_t rpn = pte & 0xfffff000;
    int wimg = (pte >> 3) & 0xf;
    bool v = pte & 0x8000000000000000ULL;
    printf("  %d: %016llX V=%d VSID=%06X RPN=%08X WIMG=%c%c%c%c\n", i, pte, v, vsid, rpn, (wimg&8)?'W':'-', (wimg&4)?'I':'-', (wimg&2)?'M':'-', (wimg&1)?'G':'-');
  }
  */
}
#endif

static void SaveFrameBuffer(const std::string& file)
{
    std::shared_ptr<uint8_t> pixels(new uint8_t[totalXRes * totalYRes * 4], std::default_delete<uint8_t[]>());
    glReadPixels(0, 0, totalXRes, totalYRes, GL_RGBA, GL_UNSIGNED_BYTE, pixels.get());
    Util::WriteSurfaceToBMP<Util::RGBA8>(file, pixels.get(), totalXRes, totalYRes, true);
}

void Screenshot()
{
    // Make a screenshot
    time_t now = std::time(nullptr);
    tm* ltm = std::localtime(&now);
    std::string file = Util::Format() << FileSystemPath::GetWritePath(FileSystemPath::Screenshots)
        << "Screenshot_"
        << std::setfill('0') << std::setw(4) << (1900 + ltm->tm_year)
        << '-'
        << std::setw(2) << (1 + ltm->tm_mon)
        << '-'
        << std::setw(2) << ltm->tm_mday
        << "_("
        << std::setw(2) << ltm->tm_hour
        << '-'
        << std::setw(2) << ltm->tm_min
        << '-'
        << std::setw(2) << ltm->tm_sec
        << ").bmp";

    std::cout << "Screenshot created: " << file << std::endl;
    SaveFrameBuffer(file);
}

/******************************************************************************
 Render State Analysis
******************************************************************************/

#ifdef DEBUG

#include "Model3/Model3GraphicsState.h"
#include "OSD/SDL/PolyAnalysis.h"
#include <filesystem>
#include <fstream>

static std::string s_gfxStatePath;
static const std::string k_gfxAnalysisPath = "GraphicsAnalysis/";

static std::string GetFileBaseName(const std::string &file)
{
  return std::filesystem::path(file).filename().string();
}

static void TestPolygonHeaderBits(IEmulator *Emu)
{
  const static std::vector<uint32_t> unknownPolyBits
  {
    0xffffffff,
    0x000000ab, // actual color
    0x000000fc,
    0x000000c0,
    0x000000a0,
    0xffffff60,
    0xff0300ff  // contour, luminous, etc.
  };

  const std::vector<uint32_t> unknownCullingNodeBits
  {
    0xffffffff,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000,
    0x00000000
  };

  GLint readBuffer;
  glGetIntegerv(GL_READ_BUFFER, &readBuffer);
  glReadBuffer(GL_FRONT);

  // Render separate image for each unknown bit
  s_runtime_config.Set("Debug/ForceFlushModels", true);
  for (int idx = 0; idx < 7; idx++)
  {
    for (int bit = 0; bit < 32; bit++)
    {
      uint32_t mask = 1 << bit;
      s_runtime_config.Set("Debug/HighlightPolyHeaderIdx", idx);
      s_runtime_config.Set("Debug/HighlightPolyHeaderMask", mask);
      if ((unknownPolyBits[idx] & mask))
      {
        Emu->RenderFrame();
        std::string file = Util::Format() << k_gfxAnalysisPath << GetFileBaseName(s_gfxStatePath) << "." << "poly" << "." << idx << "_" << Util::Hex(mask) << ".bmp";
        SaveFrameBuffer(file);
      }
    }
  }

  for (int idx = 0; idx < 10; idx++)
  {
    for (int bit = 0; bit < 32; bit++)
    {
      uint32_t mask = 1 << bit;
      s_runtime_config.Set("Debug/HighlightCullingNodeIdx", idx);
      s_runtime_config.Set("Debug/HighlightCullingNodeMask", mask);
      if ((unknownCullingNodeBits[idx] & mask))
      {
        Emu->RenderFrame();
        std::string file = Util::Format() << k_gfxAnalysisPath << GetFileBaseName(s_gfxStatePath) << "." << "culling" << "." << idx << "_" << Util::Hex(mask) << ".bmp";
        SaveFrameBuffer(file);
      }
    }
  }

  glReadBuffer(readBuffer);

  // Generate the HTML GUI
  std::string file = Util::Format() << k_gfxAnalysisPath << "_" << GetFileBaseName(s_gfxStatePath) << ".html";
  std::ofstream fs(file);
  if (!fs.good())
    ErrorLog("Unable to open '%s' for writing.", file.c_str());
  else
  {
    std::string contents = s_polyAnalysisHTMLPrologue;
    contents += "    var g_file_base_name = '" + GetFileBaseName(s_gfxStatePath) + "';\n";
    contents += "    var g_unknown_poly_bits = [" + std::string(Util::Format(",").Join(unknownPolyBits)) + "];\n";
    contents += "    var g_unknown_culling_bits = [" + std::string(Util::Format(",").Join(unknownCullingNodeBits)) + "];\n";
    contents += s_polyAnalysisHTMLEpilogue;
    fs << contents;
    printf("Produced: %s\n", file.c_str());
  }
}

#endif


/******************************************************************************
 Save States and NVRAM

 Save states and NVRAM use the same basic format. When anything changes that
 breaks compatibility with previous versions of Supermodel, the save state
 and NVRAM version numbers must be incremented as needed.

 Header block name: "Supermodel Save State" or "Supermodel NVRAM State"
 Data: Save state file version (4-byte integer), ROM set ID (up to 9 bytes,
 including terminating \0).

 Different subsystems output their own blocks.
******************************************************************************/

static const int STATE_FILE_VERSION = 6;  // save state file version
static const int NVRAM_FILE_VERSION = 0;  // NVRAM file version
static unsigned s_saveSlot = 0;           // save state slot #

static bool CheckSaveStatesSupported(IEmulator *Emu)
{
  if (Emu->SupportsSaveStates())
    return true;
  puts("Save states are not supported for this system.");
  InfoLog("Save states are not supported for this system.");
  return false;
}

static bool SaveState(IEmulator *Emu, std::string file_path = std::string())
{
  if (!CheckSaveStatesSupported(Emu))
    return false;

  CBlockFile  SaveState;

  if (file_path.empty())
    file_path = Util::Format() << FileSystemPath::GetWritePath(FileSystemPath::Saves) << Emu->GetGame().name << ".st" << s_saveSlot;
  if (Result::OKAY != SaveState.Create(file_path, "Supermodel Save State", "Supermodel Version " + SupermodelVersion()))
  {
    ErrorLog("Unable to save state to '%s'.", file_path.c_str());
    return false;
  }

  // Write file format version and ROM set ID to header block
  int32_t fileVersion = STATE_FILE_VERSION;
  SaveState.Write(&fileVersion, sizeof(fileVersion));
  SaveState.Write(Emu->GetGame().name);

  // Save state
  Emu->SaveState(&SaveState);
  SaveState.Close();
  printf("Saved state to '%s'.\n", file_path.c_str());
  InfoLog("Saved state to '%s'.", file_path.c_str());
  return true;
}

static bool LoadState(IEmulator *Emu, std::string file_path = std::string())
{
  if (!CheckSaveStatesSupported(Emu))
    return false;

  CBlockFile  SaveState;

  // Generate file path (with a write directory: its save state, else the one of the usual place)
  if (file_path.empty())
    file_path = FileSystemPath::GetReadPath(FileSystemPath::Saves, Util::Format() << Emu->GetGame().name << ".st" << s_saveSlot);

  // Open and check to make sure format is correct
  if (Result::OKAY != SaveState.Load(file_path))
  {
    ErrorLog("Unable to load state from '%s'.", file_path.c_str());
    return false;
  }

  // For an agent, a truncated state is refused rather than loaded in part (its client would run a half-loaded game)
  if (Agent::Enabled() && !SaveState.Complete())
  {
    ErrorLog("'%s' is truncated or not a save state file.", file_path.c_str());
    return false;
  }

  if (Result::OKAY != SaveState.FindBlock("Supermodel Save State"))
  {
    ErrorLog("'%s' does not appear to be a valid save state file.", file_path.c_str());
    return false;
  }

  int32_t fileVersion;
  SaveState.Read(&fileVersion, sizeof(fileVersion));
  if (fileVersion != STATE_FILE_VERSION)
  {
    ErrorLog("'%s' is incompatible with this version of Supermodel.", file_path.c_str());
    return false;
  }

  // Load
  Emu->LoadState(&SaveState);
  SaveState.Close();
  printf("Loaded state from '%s'.\n", file_path.c_str());
  InfoLog("Loaded state from '%s'.", file_path.c_str());
  return true;
}

// Automatic link: machine k of n keeps its own NVRAM (its test menu's link
// settings): <game>-link<k>-<n>.nv (a game whose settings give the number
// of machines), else <game>-link<k>.nv, else <game>.nv the first time. It is
// saved to the file it came from, <game>.nv's to <game>-link<k>.nv.
static std::vector<std::string> s_nvramSuffixes;  // most specific first; empty: <game>.nv
static std::string s_nvramSuffix;                 // the file saved
static bool s_netAutoRan = false;                 // the net board's settings come from it

static void SaveNVRAM(IEmulator *Emu)
{
  CBlockFile  NVRAM;

  std::string file_path = Util::Format() << FileSystemPath::GetWritePath(FileSystemPath::NVRAM) << Emu->GetGame().name << s_nvramSuffix << ".nv";
  if (Result::OKAY != NVRAM.Create(file_path, "Supermodel NVRAM State", "Supermodel Version " + SupermodelVersion()))
  {
    ErrorLog("Unable to save NVRAM to '%s'. Make sure directory exists!", file_path.c_str());
    return;
  }

  // Write file format version and ROM set ID to header block
  int32_t fileVersion = NVRAM_FILE_VERSION;
  NVRAM.Write(&fileVersion, sizeof(fileVersion));
  NVRAM.Write(Emu->GetGame().name);

  // Save NVRAM
  Emu->SaveNVRAM(&NVRAM);
  NVRAM.Close();
  InfoLog("Saved NVRAM to '%s'.", file_path.c_str());
}

static void LoadNVRAM(IEmulator *Emu)
{
  CBlockFile  NVRAM;

  // Generate file path (with a write directory: its NVRAM, else the one of the usual place); a linked cabinet's own
  // file first (-net-auto: <game>-link<k>-<n>.nv, then <game>-link<k>.nv), saved back where it was found
  std::string file_path = FileSystemPath::GetReadPath(FileSystemPath::NVRAM, Util::Format() << Emu->GetGame().name << ".nv");
  s_nvramSuffix = s_nvramSuffixes.empty() ? "" : s_nvramSuffixes.back();
  for (const std::string &suffix : s_nvramSuffixes)
  {
    std::string path = FileSystemPath::GetReadPath(FileSystemPath::NVRAM, Util::Format() << Emu->GetGame().name << suffix << ".nv");
    if (std::ifstream(path).good())
    {
      file_path = path;
      s_nvramSuffix = suffix;
      break;
    }
  }

  // Open and check to make sure format is correct
  if (Result::OKAY != NVRAM.Load(file_path))
  {
    //ErrorLog("Unable to restore NVRAM from '%s'.", filePath);
    return;
  }

  if (Result::OKAY != NVRAM.FindBlock("Supermodel NVRAM State"))
  {
    ErrorLog("'%s' does not appear to be a valid NVRAM file.", file_path.c_str());
    return;
  }

  int32_t fileVersion;
  NVRAM.Read(&fileVersion, sizeof(fileVersion));
  if (fileVersion != NVRAM_FILE_VERSION)
  {
    ErrorLog("'%s' is incompatible with this version of Supermodel.", file_path.c_str());
    return;
  }

  // Load
  Emu->LoadNVRAM(&NVRAM);
  NVRAM.Close();
  InfoLog("Loaded NVRAM from '%s'.", file_path.c_str());
}


/*
static void PrintGLError(GLenum error)
{
  switch (error)
  {
  case GL_INVALID_ENUM:       printf("invalid enum\n"); break;
  case GL_INVALID_VALUE:      printf("invalid value\n"); break;
  case GL_INVALID_OPERATION:  printf("invalid operation\n"); break;
  case GL_STACK_OVERFLOW:     printf("stack overflow\n"); break;
  case GL_STACK_UNDERFLOW:    printf("stack underflow\n"); break;
  case GL_OUT_OF_MEMORY:      printf("out of memory\n"); break;
  case GL_TABLE_TOO_LARGE:    printf("table too large\n"); break;
  case GL_NO_ERROR:           break;
  default:                    printf("unknown error\n"); break;
  }
}
*/

/******************************************************************************
 Video Callbacks
******************************************************************************/

static CInputs *videoInputs = NULL;
static uint32_t currentInputs = 0;
static std::string s_gameTitle;   // the in-game menu's

bool BeginFrameVideo()
{
  return true;
}

void EndFrameVideo()
{
  // Show crosshairs for light gun games
  if (videoInputs)
    s_crosshair->Update(currentInputs, videoInputs, xOffset, yOffset, xRes, yRes);

  // The in-game menu over the frame, or a notification
  if (GameMenu::IsOpen())
    GameMenu::Draw(s_runtime_config, s_gameTitle, s_configFilePath, s_gameSettingsFile);
  else
    GameMenu::DrawNotification();

  // Swap the buffers
  SDL_GL_SwapWindow(s_window);
}


/******************************************************************************
 Frame Timing
******************************************************************************/

static uint64_t s_perfCounterFrequency = 0;

// The rate of the frame limiter and of the full screen mode, read once when a game starts (RefreshRate.h)
static double s_refreshRateHz = RefreshRate::DEFAULT_HZ;

static uint64_t GetDesiredRefreshRateMilliHz(double refreshRateHz)
{
  // The refresh rate is expressed as mHz (millihertz -- Hz * 1000) in order to
  // be expressable as an integer. E.g.: 57.524 Hz -> 57524 mHz.
  uint64_t refreshRateMilliHz = uint64_t(1000.0 * refreshRateHz);
  return refreshRateMilliHz;
}

static void SuperSleepUntil(const uint64_t target)
{
  uint64_t time = SDL_GetPerformanceCounter();

  // If we're ahead of the target, we're done
  if (time >= target)
  {
    return;
  }

  // Because OS sleep is not accurate,
  // we actually sleep until a maximum of 2 milliseconds are left.
  while (int64_t(target - time) * 1000 > 2 * int64_t(s_perfCounterFrequency))
  {
    SDL_Delay(1);
    time = SDL_GetPerformanceCounter();
  }

  // Spin until requested time
  int64_t remain;
  do
  {
    // according to all available processor documentation for x86 and arm,
    // spinning should pause the processor for a short while for better
    // power efficiency and (surprisingly) overall faster system performance
    #ifdef SDL_CPUPauseInstruction
    SDL_CPUPauseInstruction();
    #endif
    remain = target - SDL_GetPerformanceCounter();
  } while (remain > 0);
}


/******************************************************************************
 Main Program Loop
******************************************************************************/

// Creates the 2D layer renderer that the emulator needs
static IRender2D *CreateRender2D(IEmulator *Emu)
{
  if (dynamic_cast<CPro1000 *>(Emu))
    return new CPro1000Render2D();
  if (dynamic_cast<CModel1 *>(Emu) || dynamic_cast<CModel2 *>(Emu))
    return new CModel1Render();
  if (dynamic_cast<CSystem32 *>(Emu))
    return new CSystem32Render();
  if (dynamic_cast<CNamcoSystem22 *>(Emu))
    return new CNamcoSystem22Render();
  if (dynamic_cast<CNamcoSystem21 *>(Emu) || dynamic_cast<CNamcoSystem21WinRun *>(Emu))
    return new CNamcoSystem21Render();
  if (dynamic_cast<CNamcoSystem23 *>(Emu))
    return new CNamcoSystem23Render();
  return new CRender2D(s_runtime_config);
}

/*
 * SetUpVideoLayout():
 *
 * The AspectRatio setting: where the renderers draw and where the image lands
 * in the window. The window's own layout (SetGLGeometry's) is taken when the
 * window has just been set up, and restored otherwise. ORIGINAL, the default:
 * the usual display, the renderers drawing in the window.
 */
static void SetUpVideoLayout(bool windowChanged)
{
  static unsigned windowXOffset, windowYOffset, windowXRes, windowYRes;
  if (windowChanged)
  {
    windowXOffset = xOffset;
    windowYOffset = yOffset;
    windowXRes = xRes;
    windowYRes = yRes;
  }
  else
  {
    xOffset = windowXOffset;
    yOffset = windowYOffset;
    xRes = windowXRes;
    yRes = windowYRes;
  }

  AspectRatio::Settings settings;
  if (!AspectRatio::FromConfig(&settings, s_runtime_config))
    ErrorLog("Unknown AspectRatio '%s', ORIGINAL used instead.", s_runtime_config["AspectRatio"].ValueAs<std::string>().c_str());
  unsigned internalWidth = s_runtime_config["InternalWidth"].ValueAsDefault<unsigned>(0);
  unsigned internalHeight = s_runtime_config["InternalHeight"].ValueAsDefault<unsigned>(0);
  bool internal = internalWidth > 0 && internalHeight > 0;
  s_presentation = settings.fit != AspectRatio::Fit::Original || internal;
  if (!s_presentation)
  {
    s_targetXOffset = xOffset;
    s_targetYOffset = yOffset;
    s_targetXRes = xRes;
    s_targetYRes = yRes;
    s_targetTotalXRes = totalXRes;
    s_targetTotalYRes = totalYRes;
    SetScissor(xOffset, yOffset, xRes, yRes, totalXRes, totalYRes);
    return;
  }

  s_layout = AspectRatio::Compute(settings, totalXRes, totalYRes, s_runtime_config["Stretch"].ValueAs<bool>(), s_runtime_config["WideScreen"].ValueAs<bool>(), float(496.0 / 384.0));

  // The internal resolution (InternalWidth x InternalHeight): the renderers draw at it, what they draw (the image, or
  // the frame's width with the wide screen hack) fitted into it at its shape, as a game patched to a resolution draws
  // its whole image then cropped; the final pass scales their image into the window
  if (internal)
  {
    float k = (std::min)(float(internalWidth) / s_layout.targetWidth, float(internalHeight) / s_layout.targetHeight);
    auto scale = [k](unsigned value) { return (std::max)(1u, unsigned(std::lround(value * k))); };
    s_layout.targetWidth = scale(s_layout.targetWidth);
    s_layout.targetHeight = scale(s_layout.targetHeight);
    s_layout.imageWidth = scale(s_layout.imageWidth);
    s_layout.imageHeight = scale(s_layout.imageHeight);
    s_layout.imageX = unsigned(std::lround(s_layout.imageX * k));
    s_layout.imageY = unsigned(std::lround(s_layout.imageY * k));
  }

  s_targetXOffset = s_layout.imageX;
  s_targetYOffset = s_layout.imageY;
  s_targetXRes = s_layout.imageWidth;
  s_targetYRes = s_layout.imageHeight;
  s_targetTotalXRes = s_layout.targetWidth;
  s_targetTotalYRes = s_layout.targetHeight;
  SetScissor(s_targetXOffset, s_targetYOffset, s_targetXRes, s_targetYRes, s_targetTotalXRes, s_targetTotalYRes);

  // The image's rectangle in the window for the light guns and their crosshairs, within the frame (cropped parts and
  // curved edges are not followed)
  float left = (std::max)(s_layout.image[0], s_layout.frame[0]);
  float top = (std::max)(s_layout.image[1], s_layout.frame[1]);
  float right = (std::min)(s_layout.image[0] + s_layout.image[2], s_layout.frame[0] + s_layout.frame[2]);
  float bottom = (std::min)(s_layout.image[1] + s_layout.image[3], s_layout.frame[1] + s_layout.frame[3]);
  xOffset = unsigned(std::lround(left));
  yOffset = unsigned(std::lround(top));
  xRes = unsigned(std::lround(right - left));
  yRes = unsigned(std::lround(bottom - top));
}

/*
 * InitRenderers():
 *
 * Once the window is set up, or after the AspectRatio setting changed: the
 * video layout, SuperAA's frame buffer, the 2D renderer recreated, both
 * renderers initialized on it and attached to the emulator.
 */
static Result InitRenderers(IEmulator *Emu, SuperAA *superAA, IRender2D *&Render2D, IRender3D *Render3D, UpscaleMode upscaleMode, bool windowChanged)
{
  SetUpVideoLayout(windowChanged);
  superAA->SetPresentation(s_presentation ? &s_layout : nullptr, totalXRes, totalYRes);
  superAA->Init(s_targetTotalXRes, s_targetTotalYRes);  // pass actual frame sizes here

  delete Render2D;
  Render2D = CreateRender2D(Emu);
  if (Result::OKAY != Render2D->Init(s_targetXOffset * aaValue, s_targetYOffset * aaValue, s_targetXRes * aaValue, s_targetYRes * aaValue, s_targetTotalXRes * aaValue, s_targetTotalYRes * aaValue, superAA->GetTargetID(), upscaleMode))
    return Result::FAIL;
  if (Render3D && Result::OKAY != Render3D->Init(s_targetXOffset * aaValue, s_targetYOffset * aaValue, s_targetXRes * aaValue, s_targetYRes * aaValue, s_targetTotalXRes * aaValue, s_targetTotalYRes * aaValue, superAA->GetTargetID()))
    return Result::FAIL;

  Emu->AttachRenderers(Render2D, Render3D, superAA);
  GameMenu::SetRenderSize(s_targetXRes * aaValue, s_targetYRes * aaValue);
  return Result::OKAY;
}

/*
 * ApplyForceFeedbackSettings():
 *
 * The joystick that plays the force feedback (ForceFeedbackDevice: a
 * joystick's name; empty, AUTO or that joystick not connected, the joysticks
 * the inputs are bound to, as the other emulators of the cabinets do), its
 * strength (ForceFeedbackGain, %) and direction (ForceFeedbackInvert).
 */
static void ApplyForceFeedbackSettings(CInputs *Inputs)
{
  std::shared_ptr<CInputSystem> system = Inputs->GetInputSystem();
  std::string device = Util::TrimWhiteSpace(s_runtime_config["ForceFeedbackDevice"].ValueAsDefault<std::string>(""));
  int joyNum = CInputSystem::FFB_BOUND_JOYSTICKS;
  if (!device.empty() && Util::ToLower(device) != "auto")
  {
    joyNum = system->FindJoystick(device);
    if (joyNum < 0)
      ErrorLog("Force feedback device '%s' not connected: the effects go to the joysticks the steering is bound to.", device.c_str());
    else
      InfoLog("Force feedback played by joystick %d, %s.", joyNum + 1, device.c_str());
  }
  float gain = std::clamp(s_runtime_config["ForceFeedbackGain"].ValueAsDefault<int>(100), 0, 300) / 100.0f;
  system->SetForceFeedbackRouting(joyNum, gain, s_runtime_config["ForceFeedbackInvert"].ValueAsDefault<bool>(false));
}

/*
 * DriveBoardOf(Emu):
 *
 * The machine's drive board (Model 1 Virtua Racing, Model 2 racing games,
 * Model 3), or null.
 */
static CDriveBoard *DriveBoardOf(IEmulator *Emu)
{
  if (CModel3 *model3 = dynamic_cast<CModel3 *>(Emu))
    return model3->GetDriveBoard();
  if (CModel2 *model2 = dynamic_cast<CModel2 *>(Emu))
    return model2->GetDriveBoard();
  if (CModel1 *model1 = dynamic_cast<CModel1 *>(Emu))
    return model1->GetDriveBoard();
  return nullptr;
}

/*
 * StopForceFeedback(Inputs, game):
 * PauseForceFeedback(Emu, Inputs, game, paused):
 *
 * The effects stopped on every input that plays them. Paused (the pause key,
 * the in-game menu), the frames that would change them no longer run: a push
 * would go on all the pause, so they stop; resumed, the drive board's are
 * played again from scratch.
 */
static void StopForceFeedback(CInputs *Inputs, const Game &game)
{
  for (const std::shared_ptr<CInput> &input : Inputs->GetGameInputs(game))
  {
    if (input->HasForceFeedback())
      input->SendForceFeedbackCmd({ FFStop, 0.0f });
  }
}

static void PauseForceFeedback(IEmulator *Emu, CInputs *Inputs, const Game &game, bool paused)
{
  if (paused)
    StopForceFeedback(Inputs, game);
  else if (CDriveBoard *board = DriveBoardOf(Emu))
    board->ResendForceFeedback();
}

/*
 * ApplyWindowSettings():
 *
 * The in-game menu changed FullScreen, BorderlessFullScreen, Stretch,
 * XResolution or YResolution: the window set up again with them, from a window
 * (its size, then the screen's mode for full screen). The renderers are set up
 * again afterwards (InitRenderers with windowChanged).
 */
static Result ApplyWindowSettings()
{
  totalXRes = xRes = s_runtime_config["XResolution"].ValueAs<unsigned>();
  totalYRes = yRes = s_runtime_config["YResolution"].ValueAs<unsigned>();
  Uint32 fullScreenFlags = FullScreenFlags();

  SDL_SetWindowFullscreen(s_window, 0);
  SDL_SetWindowSize(s_window, totalXRes, totalYRes);
  int xpos = s_runtime_config["WindowXPosition"].ValueAsDefault<int>(SDL_WINDOWPOS_CENTERED);
  int ypos = s_runtime_config["WindowYPosition"].ValueAsDefault<int>(SDL_WINDOWPOS_CENTERED);
  SDL_SetWindowPosition(s_window, xpos, ypos);
  if (fullScreenFlags == SDL_WINDOW_FULLSCREEN)
  {
    // The screen's mode closest to the resolution, at 57.5 Hz if there is one (RefreshRate)
    SDL_DisplayMode wanted{}, closest{};
    wanted.w = int(totalXRes);
    wanted.h = int(totalYRes);
    if (SDL_GetClosestDisplayMode(SDL_GetWindowDisplayIndex(s_window), &wanted, &closest) != nullptr)
      SDL_SetWindowDisplayMode(s_window, &closest);
    SetFullScreenRefreshRate(s_refreshRateHz);
  }
  return ResizeGLScreen(&xOffset, &yOffset, &xRes, &yRes, &totalXRes, &totalYRes, !s_runtime_config["Stretch"].ValueAs<bool>(), fullScreenFlags);
}

/******************************************************************************
 Settings Files
******************************************************************************/

// Sets values in an INI file and keeps all the rest (comments, layout): each in the game's section when the key is
// there, else in the global section, added after its last setting when missing. gameSection: in the game's section
// only (a setting of this ROM set's alone, as the game patches), added after its last setting, the section added at the
// end of the file when missing
static bool SetINIFileValues(const std::string &file, const std::string &game, const std::vector<std::pair<std::string, std::string>> &values,
                             const std::vector<std::string> &remove = {}, bool gameSection = false)
{
  std::string text;
  {
    std::ifstream in(file, std::ios::binary);
    std::ostringstream contents;
    contents << in.rdbuf();
    text = contents.str();
  }
  const char *newline = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";

  struct Line
  {
    std::string text;
    bool header;
    bool global;  // in the global section
    bool game;    // in the game's section
  };
  std::vector<Line> lines;
  bool global = true, inGame = false;
  for (size_t start = 0; start < text.size(); )
  {
    size_t end = text.find('\n', start);
    std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
    start = end == std::string::npos ? text.size() : end + 1;
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    std::string trimmed = Util::TrimWhiteSpace(line);
    bool header = trimmed.size() >= 2 && trimmed.front() == '[' && trimmed.back() == ']';
    if (header)
    {
      global = inGame = false;
      for (const std::string &s : Util::Format(trimmed.substr(1, trimmed.size() - 2)).Split(','))
      {
        std::string section = Util::TrimWhiteSpace(s);
        global |= section.empty() || section == "Global";
        inGame |= section == game;
      }
    }
    lines.push_back({ line, header, global, inGame });
  }

  auto keyOf = [](const std::string &line)
  {
    std::string trimmed = Util::TrimWhiteSpace(line);
    size_t equals = trimmed.find('=');
    if (trimmed.empty() || trimmed[0] == ';' || trimmed[0] == '#' || equals == std::string::npos)
      return std::string();
    return Util::TrimWhiteSpace(trimmed.substr(0, equals));
  };

  for (const auto &[key, value] : values)
  {
    std::string assignment = key + " = " + value;
    int found = -1;
    for (int pass = 0; pass < (gameSection ? 1 : 2) && found < 0; pass++)
    {
      for (size_t i = 0; i < lines.size() && found < 0; i++)
      {
        if (!lines[i].header && (pass == 0 ? lines[i].game : lines[i].global) && keyOf(lines[i].text) == key)
          found = int(i);
      }
    }
    if (found >= 0)
    {
      lines[found].text = assignment;
      continue;
    }

    if (gameSection)
    {
      // After the game's section's last setting, else after its header; the section added at the end when missing
      int header = -1, last = -1;
      for (size_t i = 0; i < lines.size(); i++)
      {
        if (lines[i].header && lines[i].game && header < 0)
          header = int(i);
        if (header >= 0 && lines[i].header && !lines[i].game)
          break;
        if (header >= 0 && !lines[i].header && !keyOf(lines[i].text).empty())
          last = int(i);
      }
      if (header < 0)
      {
        if (!lines.empty() && !Util::TrimWhiteSpace(lines.back().text).empty())
          lines.push_back({ "", false, false, false });
        lines.push_back({ "[ " + game + " ]", true, false, true });
        header = int(lines.size()) - 1;
      }
      lines.insert(lines.begin() + (last >= 0 ? last : header) + 1, { assignment, false, false, true });
      continue;
    }

    // Missing: after the first global part's last setting, else before the first other section
    size_t at = lines.size();
    int last = -1;
    for (size_t i = 0; i < lines.size(); i++)
    {
      if (lines[i].header && !lines[i].global)
      {
        at = i;
        break;
      }
      if (!lines[i].header && !keyOf(lines[i].text).empty())
        last = int(i);
    }
    if (last >= 0)
      at = size_t(last) + 1;
    lines.insert(lines.begin() + at, { assignment, false, true, false });
  }

  // The keys removed: from the global section and the game's
  lines.erase(std::remove_if(lines.begin(), lines.end(), [&](const Line &line)
  {
    return !line.header && (line.global || line.game) && std::find(remove.begin(), remove.end(), keyOf(line.text)) != remove.end();
  }), lines.end());

  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  for (const Line &line : lines)
    out << line.text << newline;
  return bool(out);
}

bool SetINIGameSetting(const std::string &file, const std::string &game, const std::string &key, const std::string &value)
{
  return SetINIFileValues(file, game, { { key, value } }, {}, true);
}

// The in-game menu's Save buttons (as hikaruloader's): for all games, its settings written into the common file
// (Supermodel.ini), which this game's own file then no longer overrides; for this game alone (forGame), only those that
// differ from the common settings, into <game>.ini beside it, a layer over the common file read after it
static bool SaveMenuSettings(const std::string &game, bool forGame)
{
  std::vector<std::pair<std::string, std::string>> values;
  auto boolean = [](const char *key) { return std::make_pair(std::string(key), std::string(s_runtime_config[key].ValueAs<bool>() ? "true" : "false")); };
  auto number = [](const char *key) { return std::make_pair(std::string(key), std::to_string(s_runtime_config[key].ValueAsDefault<unsigned>(0))); };
  values.emplace_back("AspectRatio", s_runtime_config["AspectRatio"].ValueAs<std::string>());
  values.emplace_back("CropPosition", s_runtime_config["CropPosition"].ValueAs<std::string>());
  values.push_back(boolean("CropBarrel"));
  values.emplace_back("BarrelCenter", s_runtime_config["BarrelCenter"].ValueAs<std::string>());
  values.emplace_back("BarrelRadius", s_runtime_config["BarrelRadius"].ValueAs<std::string>());
  values.push_back(number("InternalWidth"));
  values.push_back(number("InternalHeight"));
  values.push_back(boolean("FullScreen"));
  values.push_back(boolean("BorderlessFullScreen"));
  values.push_back(boolean("Stretch"));
  values.push_back(number("XResolution"));
  values.push_back(number("YResolution"));
  values.push_back(boolean("Throttle"));
  values.push_back(boolean("VSync"));
  values.push_back(boolean("ShowFrameRate"));
  values.push_back(boolean("HideCursor"));
  values.push_back(boolean("BackgroundInput"));
  values.push_back(boolean("BackgroundKeyboard"));
  values.push_back(boolean("ForceFeedback"));
  values.push_back(boolean("SimulateDriveBoard"));
  values.push_back(number("PanelSpring"));
  values.push_back(boolean("FFBEnhanced"));
  values.push_back(boolean("FFBEnhancedPlus"));
  for (const char *key : { "FFBEnhancedSelfAligning", "FFBEnhancedRoad", "FFBEnhancedImpacts", "FFBEnhancedDamper",
                           "FFBEnhancedCentring", "FFBEnhancedContactDelay", "FFBEnhancedPlusSlope", "FFBEnhancedPlusLoad",
                           "FFBEnhancedPlusKicks", "FFBEnhancedPlusSlide" })
    values.push_back(number(key));
  values.push_back(boolean("FFBSrallyc"));
  for (const char *key : { "FFBSrallycLanding", "FFBSrallycWallHit", "FFBSrallycWallScrape", "FFBSrallycCarHit", "FFBSrallycCarRub",
                           "FFBSrallycCarShove", "FFBSrallycGearShift", "FFBSrallycStones", "FFBSrallycGravel", "FFBSrallycMud", "FFBSrallycGrass",
                           "FFBSrallycJudder", "FFBSrallycAir", "FFBSrallycGameForce" })
    values.push_back(number(key));
  values.push_back(boolean("FFBScud"));
  for (const char *key : { "FFBScudDrift", "FFBScudScrub", "FFBScudCarHit", "FFBScudWallHit", "FFBScudWallScrape",
                           "FFBScudCarShove", "FFBScudCarRub", "FFBScudGearShift", "FFBScudLanding", "FFBScudGrass", "FFBScudGutter", "FFBScudRunoff",
                           "FFBScudGameForce", "FFBScudSpring", "FFBScudGameRumble" })
    values.push_back(number(key));
  values.push_back(boolean("FFBDirt"));
  for (const char *key : { "FFBDirtCentring", "FFBDirtSlide", "FFBDirtBumps", "FFBDirtLanding", "FFBDirtWallHit", "FFBDirtCarHit",
                           "FFBDirtGameForce", "FFBDirtSpring", "FFBDirtGameRumble", "FFBDirtGameFriction" })
    values.push_back(number(key));
  // The Sound, Emulation and network pages'
  auto text = [](const char *key) { return std::make_pair(std::string(key), s_runtime_config[key].ValueAs<std::string>()); };
  for (const char *key : { "SoundVolume", "MusicVolume", "MasterVolumeModel1", "MasterVolumeModel2", "MasterVolumeModel3", "MasterVolumeSystem32", "MasterVolumeNamco",
                           "NbSoundChannels", "PowerPCFrequency", "Transparency" })
    values.push_back(number(key));
  for (const char *key : { "FlipStereo", "EmulateSound", "EmulateDSB", "New3DEngine", "QuadRendering", "HighLevelGeometrizer",
                           "MultiThreaded", "GPUMultiThreaded", "SimulateNet", "NetAuto", "ScoreSync" })
    values.push_back(boolean(key));
  for (const char *key : { "BalanceLeftRight", "BalanceFrontRear", "DriveBoardDIP1", "DriveBoardDIP2", "ScoreServer", "ScoreCabinet" })
    values.push_back(text(key));
  if (!s_netAutoRan)    // (else they are what the automatic link found, not settings)
  {
    values.push_back(boolean("Network"));
    values.push_back(number("PortIn"));
    values.push_back(number("PortOut"));
    values.push_back(text("AddressOut"));
  }
  values.emplace_back("ForceFeedbackDevice", s_runtime_config["ForceFeedbackDevice"].ValueAsDefault<std::string>(""));
  values.push_back(number("ForceFeedbackGain"));
  values.push_back(boolean("ForceFeedbackInvert"));
  // The limits per effect of this platform's input systems
  for (const char *key : { "DirectInputConstForceLeftMax", "DirectInputConstForceRightMax", "DirectInputSelfCenterMax",
                           "DirectInputFrictionMax", "DirectInputDamperMax", "DirectInputVibrateMax", "XInputConstForceThreshold",
                           "XInputConstForceMax", "XInputVibrateMax", "SDLConstForceMax", "SDLSelfCenterMax", "SDLFrictionMax",
                           "SDLDamperMax", "SDLVibrateMax", "SDLConstForceThreshold" })
  {
    if (s_runtime_config.TryGet(key) != nullptr)
      values.push_back(number(key));
  }
  if (s_runtime_config.TryGet("XInputStereoVibration") != nullptr)
    values.push_back(boolean("XInputStereoVibration"));
  for (const std::string &key : GameMenu::ChangedBindings())  // the Controls page's
    values.emplace_back(key, s_runtime_config[key].ValueAs<std::string>());

  // A value as the common settings have it, read as the value saved is (a number, a boolean, text)
  auto sameAsCommon = [](const std::string &key, const std::string &value)
  {
    auto common = s_commonValues.find(key);
    if (common == s_commonValues.end())
      return false;
    const std::string &was = common->second;
    if (was == value)
      return true;
    char *end1 = nullptr, *end2 = nullptr;
    double a = strtod(was.c_str(), &end1), b = strtod(value.c_str(), &end2);
    if (end1 != was.c_str() && *end1 == '\0' && end2 != value.c_str() && *end2 == '\0')
      return a == b;
    auto boolean = [](const std::string &v) { std::string l = Util::ToLower(v); return l == "true" || l == "1" ? 1 : l == "false" || l == "0" ? 0 : -1; };
    return boolean(was) >= 0 && boolean(was) == boolean(value);
  };

  std::error_code ec;
  if (forGame)
  {
    std::vector<std::pair<std::string, std::string>> differ;
    std::vector<std::string> same;
    for (const auto &[key, value] : values)
    {
      if (sameAsCommon(key, value))
        same.push_back(key);
      else
        differ.emplace_back(key, value);
    }
    if (!std::filesystem::exists(s_gameSettingsPath, ec))
      std::ofstream(s_gameSettingsPath, std::ios::binary) << "; " << game << "'s own settings: those that differ from Supermodel.ini's\r\n[ Global ]\r\n";
    if (!SetINIFileValues(s_gameSettingsPath, game, differ, same))
    {
      ErrorLog("Unable to save the settings to '%s'.", s_gameSettingsPath.c_str());
      return false;
    }
    s_gameSettingsFile = true;
    InfoLog("Saved the in-game menu's settings that differ from the common ones (%u) to '%s'.", unsigned(differ.size()), s_gameSettingsPath.c_str());
    return true;
  }

  if (!SetINIFileValues(s_configFilePath, game, values))
  {
    ErrorLog("Unable to save the settings to '%s'.", s_configFilePath.c_str());
    return false;
  }
  // The common settings now: this game's file no longer overrides them
  std::vector<std::string> keys;
  for (const auto &[key, value] : values)
  {
    s_commonValues[key] = value;
    keys.push_back(key);
  }
  if (s_gameSettingsFile && std::filesystem::exists(s_gameSettingsPath, ec))
    SetINIFileValues(s_gameSettingsPath, game, {}, keys);
  InfoLog("Saved the in-game menu's settings to '%s'.", s_configFilePath.c_str());
  return true;
}

// The in-game menu's "Common settings" button: this game's own file removed, the common settings used from the next start
static bool UseCommonSettings(void)
{
  std::error_code ec;
  if (!std::filesystem::exists(s_gameSettingsPath, ec))
  {
    s_gameSettingsFile = false;
    return true;
  }
  if (!std::filesystem::remove(s_gameSettingsPath, ec))
  {
    ErrorLog("Unable to remove '%s'.", s_gameSettingsPath.c_str());
    return false;
  }
  s_gameSettingsFile = false;
  InfoLog("Removed '%s': this game uses the common settings from the next start.", s_gameSettingsPath.c_str());
  return true;
}

// The Real3D renderer, for the emulators that have a Real3D (Model 3,
// Pro-1000). The others (Model 1, Model 2, System 32) get none.
static IRender3D *CreateRender3D(IEmulator *Emu)
{
  bool real3D = dynamic_cast<CModel3 *>(Emu) || dynamic_cast<CPro1000 *>(Emu);
#ifdef DEBUG
  real3D |= dynamic_cast<CModel3GraphicsState *>(Emu) != nullptr;
#endif
  if (!real3D)
    return nullptr;
#ifndef SUPERMODEL_OSX
  if (!s_runtime_config["New3DEngine"].ValueAs<bool>())
    return new Legacy3D::CLegacy3D(s_runtime_config);
#endif
  // (Legacy renderer is not supported on Mac, always use new engine)
  return new New3D::CNew3D(s_runtime_config, Emu->GetGame().name);
}

#ifdef SUPERMODEL_DEBUGGER
int Supermodel(const Game &game, ROMSet *rom_set, IEmulator *Emu, CInputs *Inputs, COutputs *Outputs, std::shared_ptr<Debugger::CDebugger> Debugger)
{
  std::shared_ptr<CLogger> oldLogger;
#else
int Supermodel(const Game &game, ROMSet *rom_set, IEmulator *Emu, CInputs *Inputs, COutputs *Outputs)
{
#endif // SUPERMODEL_DEBUGGER
  std::string initialState = FileSystemPath::Native(s_runtime_config["InitStateFile"].ValueAs<std::string>());
  uint64_t    prevFPSTicks;
  unsigned    fpsFramesElapsed;
  bool        gameHasLightguns = false;
  bool        quit = false;
  bool        paused = false;
  bool        dumpTimings = false;

  // The frame limiter and the fullscreen mode read the rate once
  const double refreshRateHz = RefreshRate::GetHz(s_runtime_config, Emu->GetNativeRefreshRateHz());
  InfoLog("Refresh rate: %g Hz (system's own rate: %g Hz).", refreshRateHz, Emu->GetNativeRefreshRateHz());
  s_refreshRateHz = refreshRateHz;

  // Initialize and load ROMs
  if (Result::OKAY != Emu->Init(game, *rom_set))
    return 1;
  // The outputs need the game: its name to their clients (MAMEHooker's, BackForceFeeder's). The Sega systems give it in
  // their Init()
  if (Outputs && (game.platform == Game::PLATFORM_NAMCOSYSTEM21 || game.platform == Game::PLATFORM_NAMCOSYSTEM22 ||
                  game.platform == Game::PLATFORM_NAMCOSYSTEM23))
  {
    Outputs->SetGame(game);
    Outputs->Attached();
  }
  *rom_set = ROMSet();  // free up this memory we won't need anymore

  // Customized music for games with MPEG boards
  MpegDec::LoadCustomTracks(s_musicXMLFilePath, game);

  // Load NVRAM
  LoadNVRAM(Emu);

  // Set the video mode
  char baseTitleStr[256];
  char titleStr[256];
  totalXRes = xRes = s_runtime_config["XResolution"].ValueAs<unsigned>();
  totalYRes = yRes = s_runtime_config["YResolution"].ValueAs<unsigned>();
  snprintf(baseTitleStr, sizeof(baseTitleStr), "%s - %s", s_windowTitle.c_str(), game.title.c_str());
  SDL_SetWindowTitle(s_window, baseTitleStr);
  s_gameTitle = baseTitleStr;
  GameMenu::SetGame(game, FileSystemPath::GetReadPath(FileSystemPath::Config, "GameNotes.txt"));
  if (!s_appliedRomPatches.empty())
  {
    std::string labels;
    for (const std::string &label : s_appliedRomPatches)
      labels += (labels.empty() ? "" : ", ") + label;
    GameMenu::AddGameInfo("ROM patches", labels);
  }
  for (const std::string &error : s_romPatchErrors)
    GameMenu::AddGameInfo("Not applied", error);
  GameMenu::SetLogFile(s_logFilePath);
  GameMenu::SetInputs(Inputs);
  GameMenu::SetEmulator(Emu);
  // A write directory that cannot be written, said over the game for 20 s too, in the words of Flycast's notification
  if (!s_writeDirUnusable.empty())
    GameMenu::Notify("Cannot write to the write folder", s_writeDirUnusable +
                     "\nNothing is saved: the settings and the game saves are read from the usual folders and not written.", 20.0f);
  ApplyForceFeedbackSettings(Inputs);
  SDL_SetWindowSize(s_window, totalXRes, totalYRes);

  int xpos = s_runtime_config["WindowXPosition"].ValueAsDefault<int>(SDL_WINDOWPOS_CENTERED);
  int ypos = s_runtime_config["WindowYPosition"].ValueAsDefault<int>(SDL_WINDOWPOS_CENTERED);
  SDL_SetWindowPosition(s_window, xpos, ypos);

  if (s_runtime_config["BorderlessWindow"].ValueAs<bool>())
  {
    SDL_SetWindowBordered(s_window, SDL_FALSE);
  }

  SetFullScreenRefreshRate(refreshRateHz);

  bool stretch = s_runtime_config["Stretch"].ValueAs<bool>();
  if (Result::OKAY != ResizeGLScreen(&xOffset, &yOffset ,&xRes, &yRes, &totalXRes, &totalYRes, !stretch, FullScreenFlags()))
    return 1;

  // Info log GL information
  PrintGLInfo(false, true, false);

  // Initialize audio system
  SetAudioType(game.audio);
  SetAudioGame(game);
  if (Result::OKAY != OpenAudio(s_runtime_config))
    return 1;

  // Hide mouse if fullscreen or HideCursor, enable crosshairs for gun games
  Inputs->GetInputSystem()->SetMouseVisibility(MouseVisible());
  gameHasLightguns = !!(game.inputs & (Game::INPUT_GUN1|Game::INPUT_GUN2));
  gameHasLightguns |= game.name == "lostwsga";
  currentInputs = game.inputs;
  if (gameHasLightguns)
    videoInputs = Inputs;
  else
    videoInputs = nullptr;

  // Frame timing
  s_perfCounterFrequency = SDL_GetPerformanceFrequency();
  uint64_t perfCountPerFrame = s_perfCounterFrequency * 1000 / GetDesiredRefreshRateMilliHz(refreshRateHz);
  uint64_t nextTime = 0;

  // Initialize the renderers
  // The agent reads the frames from its target. Legacy3D draws straight into it: without depth and stencil buffers
  // there, the last polygon drawn won (cars inside out, a livery under the hood it lies on)
  SuperAA* superAA = new SuperAA(aaValue, CRTcolors, Agent::Enabled(), !s_runtime_config["New3DEngine"].ValueAs<bool>());
  IRender2D *Render2D = nullptr;
  IRender3D *Render3D = CreateRender3D(Emu);   // none for Model 1, Model 2 and System 32 (upstream's CreateRender3D)

  UpscaleMode upscaleMode = (UpscaleMode)s_runtime_config["UpscaleMode"].ValueAs<int>();
  bool pausedBeforeMenu = false;

  if (Result::OKAY != InitRenderers(Emu, superAA, Render2D, Render3D, upscaleMode, true))
    goto QuitError;

  // The scores kept by a server, put in the backup RAM before the game reads it (ScoreSync.h)
  if (s_runtime_config["ScoreSync"].ValueAs<bool>())
    ScoreSync::Start(Emu, s_runtime_config["ScoreServer"].ValueAs<std::string>(), s_runtime_config["ScoreCabinet"].ValueAs<std::string>(),
      s_runtime_config["ScoreTimeout"].ValueAs<unsigned>());

  // Reset emulator
  Emu->Reset();

  // Load initial save state if requested
  if (!initialState.empty() && !LoadState(Emu, initialState) && Agent::Enabled())
  {
    // An agent's client would otherwise run the game from power-on, unaware: stop before 'ready' (it reads EOF)
    ErrorLog("Agent mode: the initial state '%s' could not be loaded.", initialState.c_str());
    goto QuitError;
  }

  // The racing games' telemetry (TelemetryPort, TelemetryForza; the agent's tel command)
  Telemetry::Service().Init(s_runtime_config, Emu, Agent::Enabled());
  uint64_t telemetryFrame;   // (assigned apart: the gotos to QuitError above may not cross an initialization, clang and gcc)
  telemetryFrame = 0;

#ifdef SUPERMODEL_DEBUGGER
  // If debugger was supplied, set it as logger and attach it to system
  oldLogger = GetLogger();
  if (Debugger != NULL)
  {
    SetLogger(Debugger);
    Debugger->Attach();
  }
#endif // SUPERMODEL_DEBUGGER

  // Emulate!
  fpsFramesElapsed = 0;
  prevFPSTicks = SDL_GetPerformanceCounter();
  quit = false;
  paused = false;
  dumpTimings = false;
  if (Agent::Enabled())
  {
    // Agent mode: the agent runs the frames, instead of the loop below
    Agent::Run(Emu, Inputs, superAA, s_runtime_config,
      [&]() { return Inputs->Poll(&game, xOffset, yOffset, xRes, yRes); },
      [&](const std::string &path) { return SaveState(Emu, path); },
      [&](const std::string &path) { return LoadState(Emu, path); },
      [&](const std::string &request) -> std::string
      {
        // What the in-game menu does: a setting changed and applied, or saved
        std::istringstream words(request);
        std::string verb, key, value;
        words >> verb >> key >> value;
        if (verb == "set" && !key.empty())
        {
          s_runtime_config.Set(key, value);
          return Result::OKAY == InitRenderers(Emu, superAA, Render2D, Render3D, upscaleMode, false) ? "ok" : "err renderers";
        }
        if (verb == "save" || verb == "savegame")
          return (SaveMenuSettings(game.name, verb == "savegame") ? "ok " : "err ") + (verb == "savegame" ? s_gameSettingsPath : s_configFilePath);
        if (verb == "common")
          return (UseCommonSettings() ? "ok " : "err ") + s_gameSettingsPath;
        if (verb == "patch" && !key.empty())
        {
          // A game patch turned on or off and saved in the game's section, as the Game page's check box does
          bool on = value == "on" || value == "true" || value == "1";
          if (!Emu->SetGamePatch(key, on))
            return "err no such game patch";
          s_runtime_config.Set(key, on);
          return (SetINIFileValues(s_configFilePath, game.name, { { key, on ? "true" : "false" } }, {}, true) ? "ok " : "err ") + s_configFilePath;
        }
        return "err menu open|close|set KEY VALUE|save|savegame|common|patch KEY on|off";
      });
    quit = true;
  }
#ifdef DEBUG
  if (dynamic_cast<CModel3GraphicsState *>(Emu))
  {
    TestPolygonHeaderBits(Emu);
    quit = true;
  }
#endif
  while (!quit)
  {
    // Poll the inputs (while the in-game menu is open, the window's events are its own)
    if (!Inputs->Poll(&game, xOffset, yOffset, xRes, yRes))
      quit = true;
    if (GameMenu::IsOpen() && !GameMenu::ProcessEvents())
      quit = true;

    // A window resized with the mouse: its size kept as the resolution (the in-game menu's Save writes it), the
    // renderers set up again for it. Dragging an edge holds the loop on Windows: done once, at the size let go at
    if (!s_runtime_config["FullScreen"].ValueAs<bool>())
    {
      int width = 0, height = 0;
      SDL_GetWindowSize(s_window, &width, &height);
      if (width > 0 && height > 0 && (unsigned(width) != totalXRes || unsigned(height) != totalYRes))
      {
        s_runtime_config.Set("XResolution", unsigned(width));
        s_runtime_config.Set("YResolution", unsigned(height));
        if (!paused)
          Emu->PauseThreads();
        delete Render2D;
        Render2D = nullptr;
        totalXRes = xRes = unsigned(width);
        totalYRes = yRes = unsigned(height);
        if (Result::OKAY != ResizeGLScreen(&xOffset, &yOffset, &xRes, &yRes, &totalXRes, &totalYRes, !s_runtime_config["Stretch"].ValueAs<bool>(), 0) ||
            Result::OKAY != InitRenderers(Emu, superAA, Render2D, Render3D, upscaleMode, true))
          goto QuitError;
        if (!paused)
          Emu->ResumeThreads();
      }
    }

    // Render if paused, otherwise run a frame
    if (paused)
    {
      Emu->RenderFrame();
      Telemetry::Service().OnPause();
    }
    else
    {
      Emu->RunFrame();
      Telemetry::Service().OnFrame(++telemetryFrame);
      ScoreSync::Frame(Emu);
    }

#ifdef SUPERMODEL_DEBUGGER
    bool processUI = true;
    if (Debugger != NULL)
    {
      Debugger->Poll();

      // Check if debugger requests exit or pause
      if (Debugger->CheckExit())
      {
        quit = true;
        processUI = false;
      }
      else if (Debugger->CheckPause())
      {
        paused = true;
        processUI = false;
      }
    }
    if (processUI)
    {
#endif // SUPERMODEL_DEBUGGER

    // Check UI controls
    if (GameMenu::IsOpen())
    {
      // The in-game menu: its settings applied at once, saved on request; closed by UIMenu (unless it waits for an input
      // to bind), Escape or its button
      unsigned changes = GameMenu::TakeChanges();
      if (changes & GameMenu::ChangeWindow)
      {
        // As the full screen toggle below: the renderers made again for the window
        delete Render2D;
        Render2D = nullptr;
        if (Result::OKAY != ApplyWindowSettings() || Result::OKAY != InitRenderers(Emu, superAA, Render2D, Render3D, upscaleMode, true))
          goto QuitError;
      }
      else if ((changes & GameMenu::ChangeLayout) && Result::OKAY != InitRenderers(Emu, superAA, Render2D, Render3D, upscaleMode, false))
        goto QuitError;
      if (changes & GameMenu::ChangeSwapInterval)
        SDL_GL_SetSwapInterval(s_runtime_config["VSync"].ValueAs<bool>() ? 1 : 0);
      if (changes & GameMenu::ChangeInputSystem)
        Inputs->GetInputSystem()->ApplySettings();
      if (changes & GameMenu::ChangeForceFeedback)
      {
        // The effects stopped where they played and routed as now set; the drive board's are played again from scratch
        // when the game goes on (the menu pauses it)
        StopForceFeedback(Inputs, game);
        ApplyForceFeedbackSettings(Inputs);
      }
      // The game patches turned on or off: saved at once in the game's section of the common file
      for (const auto &[key, value] : GameMenu::TakePatchChanges())
      {
        bool saved = SetINIFileValues(s_configFilePath, game.name, { { key, value } }, {}, true);
        if (saved)
          InfoLog("%s = %s saved in the [ %s ] section of '%s'.", key.c_str(), value.c_str(), game.name.c_str(), s_configFilePath.c_str());
        GameMenu::SetStatus(saved ? key + " = " + value + " saved in [ " + game.name + " ] of " + s_configFilePath :
                                    "Unable to save to " + s_configFilePath);
      }
      // "Write the patched ROM files": the ROMs loaded again with the patches as now set
      if (GameMenu::TakeDumpRequest())
      {
        std::string message;
        DumpPatchedROMs(s_romZip, game.name, &message);
        GameMenu::SetStatus(message);
      }
      GameMenu::Action action = GameMenu::TakeAction();
      if (action != GameMenu::Action::None)
      {
        bool saved = action == GameMenu::Action::UseCommon ? UseCommonSettings() :
                     SaveMenuSettings(game.name, action == GameMenu::Action::SaveForGame);
        if (action == GameMenu::Action::UseCommon)
          GameMenu::SetStatus(saved ? "This game's own settings removed: the common ones from the next start" : "Unable to remove " + s_gameSettingsPath);
        else
        {
          const std::string &file = action == GameMenu::Action::SaveForGame ? s_gameSettingsPath : s_configFilePath;
          GameMenu::SetStatus((saved ? "Saved to " : "Unable to save to ") + file);
        }
      }
      if (GameMenu::CloseRequested() || (Inputs->uiMenu->Pressed() && !GameMenu::IsCapturing()))
      {
        GameMenu::Close();
        Inputs->GetInputSystem()->SetPollConsumesEvents(true);
        Inputs->GetInputSystem()->SetMouseVisibility(MouseVisible());  // the display mode or HideCursor may have changed
        if (!pausedBeforeMenu)
        {
          paused = false;
          Emu->ResumeThreads();
          SetAudioEnabled(true);
          PauseForceFeedback(Emu, Inputs, game, false);
        }
      }
    }
    else if (Inputs->uiExit->Pressed())
    {
      // Quit emulator
      quit = true;
    }
    else if (Inputs->uiReset->Pressed())
    {
      if (!paused)
      {
        Emu->PauseThreads();
        SetAudioEnabled(false);
      }

      // Reset emulator
      Emu->Reset();

#ifdef SUPERMODEL_DEBUGGER
      // If debugger was supplied, reset it too
      if (Debugger != NULL)
        Debugger->Reset();
#endif // SUPERMODEL_DEBUGGER

      if (!paused)
      {
        Emu->ResumeThreads();
        SetAudioEnabled(true);
      }

      puts("Emulator reset.");
    }
    else if (Inputs->uiPause->Pressed())
    {
      // Toggle emulator paused flag
      paused = !paused;

      if (paused)
      {
        Emu->PauseThreads();
        SetAudioEnabled(false);
        snprintf(titleStr, sizeof(titleStr), "%s (Paused)", baseTitleStr);
        SDL_SetWindowTitle(s_window, titleStr);
      }
      else
      {
        Emu->ResumeThreads();
        SetAudioEnabled(true);
        SDL_SetWindowTitle(s_window, baseTitleStr);
      }
      PauseForceFeedback(Emu, Inputs, game, paused);

      // Send paused value as output
      if (Outputs != NULL)
        Outputs->SetValue(OutputPause, paused);
    }
    else if (Inputs->uiFullScreen->Pressed())
    {
      // Toggle emulator fullscreen (borderless or not, as BorderlessFullScreen says)
      s_runtime_config.Get("FullScreen").SetValue(!s_runtime_config["FullScreen"].ValueAs<bool>());

      // Delete renderers and recreate them afterwards since GL context will most likely be lost when switching from/to fullscreen
      delete Render2D;
      Render2D = nullptr;

      // Resize screen
      totalXRes = xRes = s_runtime_config["XResolution"].ValueAs<unsigned>();
      totalYRes = yRes = s_runtime_config["YResolution"].ValueAs<unsigned>();
      bool stretchc = s_runtime_config["Stretch"].ValueAs<bool>();
      if (Result::OKAY != ResizeGLScreen(&xOffset,&yOffset,&xRes,&yRes,&totalXRes,&totalYRes,!stretchc,FullScreenFlags()))
        goto QuitError;

      // Recreate renderers and attach to the emulator
      if (Result::OKAY != InitRenderers(Emu, superAA, Render2D, Render3D, upscaleMode, true))
        goto QuitError;

      Inputs->GetInputSystem()->SetMouseVisibility(MouseVisible());
    }
    else if (Inputs->uiSaveState->Pressed())
    {
      if (!paused)
      {
        Emu->PauseThreads();
        SetAudioEnabled(false);
      }

      // Save game state
      SaveState(Emu);

      if (!paused)
      {
        Emu->ResumeThreads();
        SetAudioEnabled(true);
      }
    }
    else if (Inputs->uiChangeSlot->Pressed())
    {
      // Change save slot
      ++s_saveSlot;
      s_saveSlot %= 10; // clamp to [0,9]
      printf("Save slot: %d\n", s_saveSlot);
    }
    else if (Inputs->uiLoadState->Pressed())
    {
      if (!paused)
      {
        Emu->PauseThreads();
        SetAudioEnabled(false);
      }

      // Load game state
      LoadState(Emu);

#ifdef SUPERMODEL_DEBUGGER
      // If debugger was supplied, reset it after loading state
      if (Debugger != NULL)
        Debugger->Reset();
#endif // SUPERMODEL_DEBUGGER

      if (!paused)
      {
        Emu->ResumeThreads();
        SetAudioEnabled(true);
      }
    }
    else if (Inputs->uiMusicVolUp->Pressed())
    {
      // Increase music volume by 10%
      if (Emu->GetGame().mpeg_board != Game::MPEG_BOARD_NONE)
      {
        int vol = (std::min)(200, s_runtime_config["MusicVolume"].ValueAs<int>() + 10);
        s_runtime_config.Get("MusicVolume").SetValue(vol);
        printf("Music volume: %d%%", vol);
        if (200 == vol)
          puts(" (maximum)");
        else
          printf("\n");
      }
      else
        puts("This game does not have an MPEG music board.");
    }
    else if (Inputs->uiMenu->Pressed())
    {
      // Open the in-game menu: the game is paused while it is open, and it takes the window's events
      if (GameMenu::Open(s_window))
      {
        pausedBeforeMenu = paused;
        if (!paused)
        {
          paused = true;
          Emu->PauseThreads();
          SetAudioEnabled(false);
          PauseForceFeedback(Emu, Inputs, game, true);
        }
        Inputs->GetInputSystem()->SetPollConsumesEvents(false);
      }
      else
        ErrorLog("Unable to open the in-game menu.");
    }
    else if (Inputs->uiMusicVolDown->Pressed())
    {
      // Decrease music volume by 10%
      if (Emu->GetGame().mpeg_board != Game::MPEG_BOARD_NONE)
      {
        int vol = (std::max)(0, s_runtime_config["MusicVolume"].ValueAs<int>() - 10);
        s_runtime_config.Get("MusicVolume").SetValue(vol);
        printf("Music volume: %d%%", vol);
        if (0 == vol)
          puts(" (muted)");
        else
          printf("\n");
      }
      else
        puts("This game does not have an MPEG music board.");
    }
    else if (Inputs->uiSoundVolUp->Pressed())
    {
      // Increase sound volume by 10%
    int vol = (std::min)(200, s_runtime_config["SoundVolume"].ValueAs<int>() + 10);
      s_runtime_config.Get("SoundVolume").SetValue(vol);
      printf("Sound volume: %d%%", vol);
      if (200 == vol)
        puts(" (maximum)");
      else
        printf("\n");
    }
    else if (Inputs->uiSoundVolDown->Pressed())
    {
      // Decrease sound volume by 10%
      int vol = (std::max)(0, s_runtime_config["SoundVolume"].ValueAs<int>() - 10);
      s_runtime_config.Get("SoundVolume").SetValue(vol);
      printf("Sound volume: %d%%", vol);
      if (0 == vol)
        puts(" (muted)");
      else
        printf("\n");
    }
#ifdef SUPERMODEL_DEBUGGER
    else if (Inputs->uiDumpInpState->Pressed())
    {
      // Dump input states
      Inputs->DumpState(&game);
    }
    else if (Inputs->uiDumpTimings->Pressed())
    {
      dumpTimings = !dumpTimings;
    }
#endif
    else if (Inputs->uiSelectCrosshairs->Pressed() && gameHasLightguns)
    {
      int crosshairs = (s_runtime_config["Crosshairs"].ValueAs<unsigned>() + 1) & 3;
      s_runtime_config.Get("Crosshairs").SetValue(crosshairs);
      switch (crosshairs)
      {
      case 0: puts("Crosshairs disabled.");             break;
      case 3: puts("Crosshairs enabled.");              break;
      case 1: puts("Showing Player 1 crosshair only."); break;
      case 2: puts("Showing Player 2 crosshair only."); break;
      }
    }
    else if (Inputs->uiClearNVRAM->Pressed())
    {
      // Clear NVRAM
      Emu->ClearNVRAM();
      puts("NVRAM cleared.");
    }
    else if (Inputs->uiToggleFrLimit->Pressed())
    {
      // Toggle frame limiting
      s_runtime_config.Get("Throttle").SetValue(!s_runtime_config["Throttle"].ValueAs<bool>());
      printf("Frame limiting: %s\n", s_runtime_config["Throttle"].ValueAs<bool>() ? "On" : "Off");
    }
    else if (Inputs->uiScreenshot->Pressed())
    {
      // Make a screenshot
      Screenshot();
    }
#ifdef SUPERMODEL_DEBUGGER
      else if (Debugger != NULL && Inputs->uiEnterDebugger->Pressed())
      {
        // Break execution and enter debugger
        Debugger->ForceBreak(true);
      }
    }
#endif // SUPERMODEL_DEBUGGER

    // Refresh rate (frame limiting)
    if (paused || s_runtime_config["Throttle"].ValueAs<bool>())
    {
        SuperSleepUntil(nextTime);
        nextTime = SDL_GetPerformanceCounter() + perfCountPerFrame;
    }

    // Measure frame rate
    uint64_t currentFPSTicks = SDL_GetPerformanceCounter();
    if (s_runtime_config["ShowFrameRate"].ValueAs<bool>())
    {
      fpsFramesElapsed += 1;
      uint64_t measurementTicks = currentFPSTicks - prevFPSTicks;
      if (measurementTicks >= s_perfCounterFrequency) // update FPS every 1 second (s_perfCounterFrequency is how many perf ticks in one second)
      {
        double fps = double(fpsFramesElapsed) / (double(measurementTicks) / double(s_perfCounterFrequency));
        snprintf(titleStr, sizeof(titleStr), "%s - %1.3f FPS%s", baseTitleStr, fps, paused ? " (Paused)" : "");
        SDL_SetWindowTitle(s_window, titleStr);
        prevFPSTicks = currentFPSTicks;   // reset tick count
        fpsFramesElapsed = 0;             // reset frame count
      }
    }

    if (dumpTimings && !paused)
    {
      if (CModel3 *M = dynamic_cast<CModel3 *>(Emu))
        M->DumpTimings();
      else if (CPro1000 *P = dynamic_cast<CPro1000 *>(Emu))
        P->DumpTimings();
    }
  }

  // Make sure all threads are paused before shutting down
  Emu->PauseThreads();
  GameMenu::Shutdown();

#ifdef SUPERMODEL_DEBUGGER
  // If debugger was supplied, detach it from system and restore old logger
  if (Debugger != NULL)
  {
    Debugger->Detach();
    SetLogger(oldLogger);
  }
#endif // SUPERMODEL_DEBUGGER

  // Save NVRAM, before the score server, which may not answer, is waited for
  SaveNVRAM(Emu);

  ScoreSync::Stop(Emu);

  Telemetry::Service().Shutdown();

  // Close audio
  CloseAudio();

  // Shut down renderers
  delete Render2D;
  delete Render3D;
  delete superAA;

  return 0;

  // Quit with an error
QuitError:
  ScoreSync::Stop(Emu);
  GameMenu::Shutdown();
  delete Render2D;
  delete Render3D;
  delete superAA;

  return 1;
}


/******************************************************************************
 Entry Point and Command Line Processing
******************************************************************************/

// Configuration file is generated whenever it is not present. We no longer
// distribute it with Supermodel to make it easier to upgrade Supermodel from
// .zip archives without accidentally overwriting the configuration.
static void WriteDefaultConfigurationFileIfNotPresent()
{
    // Nothing is written with a write directory that cannot be written
    if (!s_writeDirUnusable.empty())
        return;

    // Test whether file exists by opening it
    FILE* fp = fopen(s_configFilePath.c_str(), "r");
    if (fp)
    {
        fclose(fp);
        return;
    }

    // Write config
    fp = fopen(s_configFilePath.c_str(), "w");
    if (!fp)
    {
        ErrorLog("Unable to write default configuration file to %s", s_configFilePath.c_str());
        return;
    }
    fputs(DefaultConfigFileContents().c_str(), fp);
    fclose(fp);
    InfoLog("Wrote default configuration file to %s", s_configFilePath.c_str());
}

// Whether Supermodel can write in a write directory: it and its Config folder made, a file written there then
// removed; why, if not
static bool CanWriteIn(const std::filesystem::path &dir, std::string &why)
{
  std::error_code ec;
  std::filesystem::path config = dir / "Config";
  std::filesystem::create_directories(config, ec);
  if (ec)
  {
    std::string reason = Util::TrimWhiteSpace(ec.message());
    while (!reason.empty() && reason.back() == '.')
      reason.pop_back();
    why = "it or its Config folder cannot be made (" + reason + ")";
    return false;
  }
  std::filesystem::path probe = config / ".write-test";
  bool written;
  {
    std::ofstream out(probe, std::ios::binary | std::ios::trunc);
    out << "Supermodel";
    out.close();
    written = !out.fail();
  }
  std::filesystem::remove(probe, ec);
  if (!written)
    why = "no file can be written in it";
  return written;
}

// The write directory (-write-dir=<path>, or WriteDirectory in the [Global] section of the usual Supermodel.ini): when
// set, Supermodel writes nothing elsewhere, so that the rest of the disk can be read only. The user's settings are
// read and saved there (Config/Supermodel.ini, the usual one copied at the first run); each game's NVRAM, save states,
// screenshots and dumps go to a folder named after it, the log to its root; Games.xml, Music.xml, NVRAM and save
// states are read from it first, else from their usual places. A relative path is relative to Supermodel's folder.
// One that cannot be created or written (or the settings copied into) stays where everything is written, so that
// every write fails: the usual places are only read, settings and NVRAM included, never written (the owner: they are
// the templates, and two emulators started by accident on one write directory must not break them). Called first,
// before anything is written.
static void ResolveWriteDirectory(int argc, char **argv)
{
  std::string dir;
  for (int i = 1; i < argc; i++)
  {
    std::string arg(argv[i]);
    for (const std::string option : { "-write-dir=", "--write-dir=" })
    {
      if (arg.compare(0, option.size(), option) == 0)
        dir = arg.substr(option.size());
    }
  }
  std::error_code ec;
  if (dir.empty() && std::filesystem::exists(s_configFilePath, ec))
  {
    Util::Config::Node usual("Global");
    Util::Config::FromINIFile(&usual, s_configFilePath);
    dir = usual["WriteDirectory"].ValueAsDefault<std::string>(std::string());
  }
  if (dir.empty())
    return;

  std::filesystem::path path(dir);
  if (path.is_relative())
  {
    char *base = SDL_GetBasePath();
    if (base)
    {
      path = std::filesystem::path(base) / path;
      SDL_free(base);
    }
  }
  path = path.lexically_normal();
  std::string why;
  bool writable = CanWriteIn(path, why);
  FileSystemPath::SetWriteDirectory(path.string());

  std::string usualConfig = s_configFilePath;
  std::string config = FileSystemPath::GetWritePath(FileSystemPath::Config) + "Supermodel.ini";
  if (writable && !std::filesystem::exists(config, ec) && std::filesystem::exists(usualConfig, ec))
  {
    std::filesystem::copy_file(usualConfig, config, ec);
    if (ec)
    {
      writable = false;
      why = Util::Format() << "the settings (" << usualConfig << ") cannot be copied there (" << ec.message() << ")";
    }
  }
  if (!writable)
  {
    // Read from the usual places, written nowhere. Printed now, where the console shows it, and logged once the log
    // is open (see main())
    s_writeDirError = Util::Format() << "The write directory '" << path.string() << "' cannot be written: " << why
      << ". The settings, NVRAM and saves are read from their usual places and nothing is saved.";
    fprintf(stderr, "%s\n", s_writeDirError.c_str());
    s_writeDirUnusable = path.string();
    s_settingsToRead = usualConfig;
  }
  s_configFilePath = config;
  s_gameXMLFilePath = FileSystemPath::GetReadPath(FileSystemPath::Config, "Games.xml");
  s_musicXMLFilePath = FileSystemPath::GetReadPath(FileSystemPath::Config, "Music.xml");
  s_logFilePath = FileSystemPath::GetWritePath(FileSystemPath::Log) + "Supermodel.log";
}

// With a write directory, a log file given by a relative path (-log-output) goes there too
static void PutLogFilesInWriteDirectory(Util::Config::Node &config)
{
  if (!FileSystemPath::HasWriteDirectory())
    return;
  std::vector<std::string> outputs = Util::Format(config["LogOutput"].ValueAsDefault<std::string>(std::string())).Split(',');
  std::vector<std::string> placed;
  for (const std::string &output : outputs)
  {
    std::string name = Util::TrimWhiteSpace(output);
    std::string lower = Util::ToLower(name);
    if (!name.empty() && lower != "stdout" && lower != "stderr" && lower != "syslog" &&
        std::filesystem::path(name).is_relative())
      name = FileSystemPath::GetWritePath(FileSystemPath::Log) + name;
    placed.push_back(name);
  }
  config.Set("LogOutput", Util::Format(",").Join(placed).str());
}

// Create and configure inputs
static Result ConfigureInputs(CInputs *Inputs, Util::Config::Node *fileConfig, Util::Config::Node *runtimeConfig, const Game &game, bool configure)
{
  Inputs->LoadFromConfig(*runtimeConfig);

  // If the user wants to configure the inputs, do that now
  if (configure)
  {
    std::string title(s_windowTitle + " - ");
    if (game.name.empty())
      title.append("Configuring Default Inputs...");
    else
      title.append(Util::Format() << "Configuring Inputs for: " << game.title);
    SDL_SetWindowTitle(s_window, title.c_str());

    // Extract the relevant INI section (which will be the global section if no
    // game was specified, otherwise the game's node) in the file config, which
    // will be written back to disk
    Util::Config::Node *fileConfigRoot = game.name.empty() ? fileConfig : fileConfig->TryGet(game.name);
    if (fileConfigRoot == nullptr)
    {
      fileConfigRoot = &fileConfig->Add(game.name);
    }

    // Configure the inputs
    if (Inputs->ConfigureInputs(game, xOffset, yOffset, xRes, yRes))
    {
      // Write input configuration and input system settings to config file
      Inputs->StoreToConfig(fileConfigRoot);
      Util::Config::WriteINIFile(s_configFilePath, *fileConfig, TimestampedConfigFileComment("Updated from input configuration."));

      // Also save to runtime configuration in case we proceed and play
      Inputs->StoreToConfig(runtimeConfig);
    }
    else
      puts("Configuration aborted...");
    puts("");
  }

  return Result::OKAY;
}

// Print game list
static void PrintGameList(const std::string &xml_file, const std::map<std::string, Game> &games)
{
  puts("");
  if (games.empty())
  {
    puts("No games defined.");
    return;
  }
  printf("Games defined in %s:\n", xml_file.c_str());
  puts("");
  puts("    ROM Set          Title");
  puts("    -------          -----");
  for (auto &v: games)
  {
    const Game &game = v.second;
    printf("    %s", game.name.c_str());
    for (size_t i = game.name.length(); i < 10; i++)  // pad for alignment
      printf(" ");
    if (!game.version.empty())
      printf("       %s (%s)\n", game.title.c_str(), game.version.c_str());
    else
      printf("       %s\n", game.title.c_str());
  }
}

// Print the patch sets of all games, or of one game if game_name is not empty
static bool PrintPatchSets(const std::string &xml_file, const std::string &overlay_dir, const std::map<std::string, Game> &games, const std::string &game_name)
{
  puts("");
  std::vector<const Game *> listed;
  if (!game_name.empty())
  {
    auto it = games.find(game_name);
    if (it == games.end())
    {
      ErrorLog("Cannot list patch sets: '%s' is not defined in %s.", game_name.c_str(), xml_file.c_str());
      return true;
    }
    if (it->second.patch_sets.empty())
    {
      printf("'%s' has no patch sets.\n", game_name.c_str());
      return false;
    }
    listed.push_back(&it->second);
  }
  else
  {
    for (auto &v: games)
    {
      if (!v.second.patch_sets.empty())
        listed.push_back(&v.second);
    }
    if (listed.empty())
    {
      printf("No patch sets defined in %s or the overlays in %s.\n", xml_file.c_str(), overlay_dir.c_str());
      return false;
    }
  }

  size_t name_width = 0;
  for (const Game *game: listed)
  {
    for (auto &patch_set: game->patch_sets)
      name_width = (std::max)(name_width, patch_set.name.length());
  }

  printf("Patch sets defined in %s and the overlays in %s:\n", xml_file.c_str(), overlay_dir.c_str());
  for (const Game *game: listed)
  {
    puts("");
    printf("    %s (%s)\n", game->name.c_str(), game->title.c_str());
    for (auto &patch_set: game->patch_sets)
      printf("      %-*s  %-3s  %s\n", int(name_width), patch_set.name.c_str(), patch_set.default_on ? "on" : "off", patch_set.description.c_str());
  }
  return false;
}

static void LogConfig(const Util::Config::Node &config)
{
  InfoLog("Runtime configuration:");
  for (auto &child: config)
  {
    if (child.Empty())
      InfoLog("  %s=<empty>", child.Key().c_str());
    else
      InfoLog("  %s=%s", child.Key().c_str(), child.ValueAs<std::string>().c_str());
  }
  InfoLog("");
}

Util::Config::Node DefaultConfig()
{
  Util::Config::Node config("Global");

  // Names the GUI shows for a setting's list of values, in list order (the config file keeps the values)
  auto SetLabels = [&config](const std::string& key, const std::vector<std::string>& labels)
  {
    config[key].GetValue()->GetValueRange()->SetLabels(labels);
  };

  config.Set("GameXMLFile", s_gameXMLFilePath);
  config.Set("GameXMLOverlayDirectory", s_gameXMLOverlayPath);
  config.Set("InitStateFile", "");
  // Changes to the game's default patch sets. The GUI shows it with its own
  // controls, because the patch sets depend on the game: no tab has this group.
  config.Set<std::string>("Patches", "", "Patches", "", "");
  // CModel3
  config.Set("PowerPCFrequency", 0u, "Core", 0u, 200u);
  config["PowerPCFrequency"].GetValue()->GetValueRange()->SetSliderFormat("%u MHz", "Auto"); // 0 = chosen by default game stepping
  config["PowerPCFrequency"].GetValue()->GetValueRange()->SetNote("Model 3 only");
  config.Set("MultiThreaded", true,"Core");
  config.Set("GPUMultiThreaded", true, "Core");
  config.Set("IdleSkip", true, "Core");
  // CModel1, CModel2: the video board's geometrizer simulated (high level,
  // fast), else its DSP programs run (low level, more accurate). Model 2:
  // only 2B has the low level one (2A/2C are always simulated)
  config.Set("HighLevelGeometrizer", true, "Core");
  config["HighLevelGeometrizer"].GetValue()->GetValueRange()->SetNote("Model 1/2 only");
  // CModel1, CModel2, CNamcoSystem23: how translucent polygons (Model 1 moire,
  // Model 2 checkerboard, System 23 half blend) are drawn: every other pixel
  // (1x1), every other pixel of the native grid (scaled with the resolution),
  // or blended 50% (System 23: as Original)
  config.Set("Transparency", 0, "Video", 0, 0, { 0,1,2 });
  SetLabels("Transparency", { "Original", "Moire", "Blend" });
  config["Transparency"].GetValue()->GetValueRange()->SetNote("Model 1/2, Namco System 23 (Blend: as Original)");
  config.Set<std::string>("ROMDirectory", FileSystemPath::GetPath(FileSystemPath::ROMs), "Core", "", ""); // where the GUI looks for <romset>.zip
  // 2D and 3D graphics engines
#ifndef SUPERMODEL_OSX
  config.Set("MultiTexture", false, "Legacy3D");
  config.Set<std::string>("VertexShader", "", "Legacy3D", "", "");
  config.Set<std::string>("FragmentShader", "", "Legacy3D", "", "");
#endif

  // CSoundBoard
  config.Set("EmulateSound", true, "Sound");
  config.Set("Balance", 0.0f, "Sound", -100.f, 100.f);
  config.Set("BalanceLeftRight", 0.0f, "Sound", -100.f, 100.f);
  config.Set("BalanceFrontRear", 0.0f, "Sound", -100.f, 100.f);
  config.Set("NbSoundChannels", 4, "Sound", 0, 0, { 1,2,4 });
  SetLabels("NbSoundChannels", { "Mono", "Stereo", "Quad (4 channels)" });
  // CDSB

  config.Set("EmulateDSB", true, "Sound");
  config.Set("SoundVolume", 100, "Sound", 0, 200);
  config.Set("MusicVolume", 100, "Sound", 0, 200);
  // The whole mix by platform, after SoundVolume and MusicVolume, in % (0-400; past full scale it clips): Audio.cpp
  config.Set("MasterVolumeModel1", 100, "Sound", 0, 400);
  config.Set("MasterVolumeModel2", 100, "Sound", 0, 400);
  config.Set("MasterVolumeModel3", 100, "Sound", 0, 400);
  config.Set("MasterVolumeSystem32", 100, "Sound", 0, 400);
  config.Set("MasterVolumeNamco", 100, "Sound", 0, 400);
  // CDriveBoard
  config.Set("ForceFeedback", false, "ForceFeedback");
  // The drive board's program run by its Z80 (emulated), or its logic (simulated: EPR-18261 so far)
  config.Set("SimulateDriveBoard", false, "ForceFeedback");
  // The light centring spring of the Daytona USA, Sega Rally and Virtua Racing panels (their boards drive a clutch), in
  // % of Sega Rally's strongest torque; the other panels have none
  config.Set("PanelSpring", 20u, "ForceFeedback", 0u, 100u);
  // ECA (Sega Rally 2's drive board program): a centring spring under its torque, in % (0 none; WheelBoard.cpp), set
  // in ECA's section by its Game page
  config.Set("EcaSpring", 30u, "ForceFeedback", 0u, 100u);
  // Sega Rally 2's ENHANCED force feedback (Model3/Srally2Ffb.h, the native PC port's FFB MODE ENHANCED): during a
  // race, the wheel's force worked out from the car instead of the drive board's; its strengths in %, the wheel's
  // damper meanwhile, the low speed centring, and the frames a car-to-car hit waits to fall with the picture
  config.Set("FFBEnhanced", false, "ForceFeedback");
  config.Set("FFBEnhancedPlus", false, "ForceFeedback");
  config.Set("FFBEnhancedPlusSlope", 50u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedPlusLoad", 50u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedPlusKicks", 50u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedPlusSlide", 50u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedSelfAligning", 70u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedRoad", 50u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedImpacts", 70u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedDamper", 20u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedCentring", 25u, "ForceFeedback", 0u, 100u);
  config.Set("FFBEnhancedContactDelay", 4u, "ForceFeedback", 0u, 15u);
  config.Set("FFBSrallyc", false, "ForceFeedback");
  config.Set("FFBSrallycLanding", 200u, "ForceFeedback", 0u, 300u);
  config.Set("FFBSrallycWallHit", 140u, "ForceFeedback", 0u, 200u);
  config.Set("FFBSrallycCarHit", 160u, "ForceFeedback", 0u, 200u);
  config.Set("FFBSrallycCarRub", 12u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycGearShift", 70u, "ForceFeedback", 0u, 200u);
  config.Set("FFBSrallycStones", 55u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycGravel", 50u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycMud", 35u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycGrass", 40u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycJudder", 25u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycAir", 25u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycCarShove", 40u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycWallScrape", 30u, "ForceFeedback", 0u, 100u);
  config.Set("FFBSrallycGameForce", 100u, "ForceFeedback", 0u, 200u);
  config.Set("FFBScud", false, "ForceFeedback");
  config.Set("FFBScudDrift", 100u, "ForceFeedback", 0u, 100u);
  config.Set("FFBScudScrub", 50u, "ForceFeedback", 0u, 100u);
  config.Set("FFBScudCarHit", 150u, "ForceFeedback", 0u, 200u);
  config.Set("FFBScudWallHit", 110u, "ForceFeedback", 0u, 200u);
  config.Set("FFBScudWallScrape", 35u, "ForceFeedback", 0u, 100u);
  config.Set("FFBScudCarShove", 40u, "ForceFeedback", 0u, 100u);
  config.Set("FFBScudCarRub", 30u, "ForceFeedback", 0u, 100u);
  config.Set("FFBScudGearShift", 50u, "ForceFeedback", 0u, 200u);
  config.Set("FFBScudLanding", 100u, "ForceFeedback", 0u, 200u);
  config.Set("FFBScudGrass", 45u, "ForceFeedback", 0u, 100u);
  config.Set("FFBScudGutter", 50u, "ForceFeedback", 0u, 100u);
  config.Set("FFBScudRunoff", 40u, "ForceFeedback", 0u, 100u);
  config.Set("FFBScudGameForce", 0u, "ForceFeedback", 0u, 200u);
  config.Set("FFBScudSpring", 100u, "ForceFeedback", 0u, 200u);
  config.Set("FFBScudGameRumble", 100u, "ForceFeedback", 0u, 100u);
  config.Set("FFBDirt", false, "ForceFeedback");
  config.Set("FFBDirtCentring", 80u, "ForceFeedback", 0u, 100u);
  config.Set("FFBDirtSlide", 80u, "ForceFeedback", 0u, 100u);
  config.Set("FFBDirtBumps", 80u, "ForceFeedback", 0u, 100u);
  config.Set("FFBDirtLanding", 100u, "ForceFeedback", 0u, 200u);
  config.Set("FFBDirtWallHit", 100u, "ForceFeedback", 0u, 200u);
  config.Set("FFBDirtCarHit", 100u, "ForceFeedback", 0u, 200u);
  config.Set("FFBDirtGameForce", 0u, "ForceFeedback", 0u, 200u);
  config.Set("FFBDirtSpring", 0u, "ForceFeedback", 0u, 200u);
  config.Set("FFBDirtGameRumble", 0u, "ForceFeedback", 0u, 100u);
  config.Set("FFBDirtGameFriction", 10u, "ForceFeedback", 0u, 100u);
  // The drive board's DIP switches, per game (the in-game menu's Force Feedback page): switches 1 to 8, '1' ON, '0' OFF;
  // empty, the board's own (CDriveBoard::DIPSetting)
  config.Set<std::string>("DriveBoardDIP1", "", "ForceFeedback", "", "");
  config.Set<std::string>("DriveBoardDIP2", "", "ForceFeedback", "", "");
  // The drive boards' strength DIP switches, 1 (all OFF, as the boards leave the factory) to 8. Upstream's setting, kept
  // for the files that have it; DriveBoardDIP1 (the in-game menu's DIP switches) replaces it when set
  config.Set("ForceFeedbackStrength", 1u, "ForceFeedback", 1u, 8u);
  // The joystick that plays the effects (a joystick's name; empty: the joysticks the inputs are bound to), their
  // strength in % and the constant force inverted. Set in the in-game menu's Controls page, or with --set
  // ForceFeedback.FFB_DEVICE, FFB_STRENGTH and FFB_INVERT (linuxloader's names); not shown by the launcher
  config.Set<std::string>("ForceFeedbackDevice", "");
  config.Set("ForceFeedbackGain", 100u);
  config.Set("ForceFeedbackInvert", false);

  // Platform-specific/UI
  config.Set("New3DEngine", true, "Video");
  config["New3DEngine"].GetValue()->GetValueRange()->SetNote("Model 3 only");
  config.Set("QuadRendering", true, "Video");
  config["QuadRendering"].GetValue()->GetValueRange()->SetNote("Model 2/3 only");
  config.Set("SoftwareRendering", false);  // for debugging: not in the GUI, no command-line option
  config.Set("XResolution", 496, "Video");
  config.Set("YResolution", 384, "Video");
  config.SetEmpty("WindowXPosition");
  config.SetEmpty("WindowYPosition");
  config.Set("FullScreen", false, "Video");
  // With FullScreen: a borderless window covering the screen at the desktop's resolution, without a video mode change
  config.Set("BorderlessFullScreen", false, "Video");
  config.Set("BorderlessWindow", false, "Video");
  config.Set("Supersampling", 1, "Video", 1, 8);
  config.Set("CRTcolors", int(0), "Video", 0, 0, { 0,1,2,3,4,5 });
  SetLabels("CRTcolors", { "None", "ARI/D93 (JP games)", "PVM_20M2U/D93", "BT601_525/D93", "BT601_525/D65 (US games)", "BT601_625/D65 (EUR/AUS games)" });
  config.Set("UpscaleMode", 2, "Video", 0, 0, { 0,1,2,3 });
  SetLabels("UpscaleMode", { "None (sharp pixels)", "Biquintic", "Bilinear", "Bicubic" });
  config.Set("WideScreen", false, "Video");
  config.Set("Stretch", false, "Video");
  config.Set("WideBackground", false, "Video");
  // The frame the image is shown in and how it fills it, same names and values as the cabinets' other emulators
  config.Set<std::string>("AspectRatio", "ORIGINAL", "Video", "", "", { AspectRatio::kNames[0], AspectRatio::kNames[1], AspectRatio::kNames[2], AspectRatio::kNames[3], AspectRatio::kNames[4], AspectRatio::kNames[5], AspectRatio::kNames[6] });
  SetLabels("AspectRatio", { AspectRatio::kLabels[0], AspectRatio::kLabels[1], AspectRatio::kLabels[2], AspectRatio::kLabels[3], AspectRatio::kLabels[4], AspectRatio::kLabels[5], AspectRatio::kLabels[6] });
  config.Set("CropPosition", 0, "Video", -100, 100);
  config.Set("CropBarrel", false, "Video");
  config.Set("BarrelCenter", 60, "Video", 0, 100);
  config.Set("BarrelRadius", 50, "Video", 10, 300);
  // The size the image is drawn at, then scaled into the frame; 0: the size it has in the window. Set in the in-game
  // menu's Display page, or with --set Display.WIDTH and HEIGHT (linuxloader's names); not shown by the launcher
  config.Set("InternalWidth", 0u);
  config.Set("InternalHeight", 0u);
  config.Set("VSync", true, "Video");
  config.Set("Throttle", true, "Video");
  config.Set("RefreshRate", RefreshRate::DEFAULT_HZ, "Video", 0.0f, 0.0f, { RefreshRate::NATIVE, 57.524f, 60.f });
  SetLabels("RefreshRate", { "Original system rate", "57.524 Hz", "60 Hz" });
  config.Set("ShowFrameRate", false, "Video");
  // The mouse pointer hidden over the window in any display mode (always in full screen), shown while the in-game menu
  // is open; linuxloader's HIDE_CURSOR, on by default as there. Set in the in-game menu's Display page; not shown by the
  // launcher
  config.Set("HideCursor", true);
  config.Set("Crosshairs", int(0), "Video", 0, 0, { 0,1,2,3 });
  SetLabels("Crosshairs", { "None", "Player 1 only", "Player 2 only", "Players 1 & 2" });
  config.Set<std::string>("CrosshairStyle", "vector", "Video", "", "", { "bmp","vector" });
  SetLabels("CrosshairStyle", { "Bitmap", "Vector" });
  config.Set("NoWhiteFlash", false, "Video");
  config.Set("FlipStereo", false, "Sound");
#ifdef SUPERMODEL_WIN32
  config.Set<std::string>("InputSystem", "dinput", "Core", "", "", { "sdl","sdlgamepad","dinput","xinput","rawinput" });
  SetLabels("InputSystem", { "SDL (joystick)", "SDL (gamepad)", "DirectInput", "XInput", "Raw Input (multiple mice/keyboards)" });
  // DirectInput: read the joysticks, and play their force feedback, while the window is in the background (SDL always does)
  config.Set("BackgroundInput", false, "Core");
  // DirectInput, Raw Input: read the keyboard too while another window has the focus (a cabinet's Escape behind its
  // front-end)
  config.Set("BackgroundKeyboard", false, "Core");
  // DirectInput ForceFeedback
  config.Set("DirectInputConstForceLeftMax", 100, "ForceFeedback", 0, 100);
  config.Set("DirectInputConstForceRightMax", 100, "ForceFeedback", 0, 100);
  config.Set("DirectInputSelfCenterMax", 100, "ForceFeedback", 0, 100);
  config.Set("DirectInputFrictionMax", 100, "ForceFeedback", 0, 100);
  config.Set("DirectInputDamperMax", 100, "ForceFeedback", 0, 100);
  config.Set("DirectInputVibrateMax", 100, "ForceFeedback", 0, 100);
  // XInput ForceFeedback
  config.Set("XInputConstForceThreshold", 30, "ForceFeedback", 0, 100);
  config.Set("XInputConstForceMax", 100, "ForceFeedback", 0, 100);
  config.Set("XInputVibrateMax", 100, "ForceFeedback", 0, 100);
  config.Set("XInputStereoVibration", true, "ForceFeedback");
  // SDL ForceFeedback
  config.Set("SDLConstForceMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLSelfCenterMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLFrictionMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLDamperMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLVibrateMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLConstForceThreshold", 30, "ForceFeedback", 0, 100);
#else
  config.Set<std::string>("InputSystem", "sdl", "Core", "", "", { "sdl","sdlgamepad" });
  SetLabels("InputSystem", { "SDL (joystick)", "SDL (gamepad)" });
  // SDL ForceFeedback
  config.Set("SDLConstForceMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLSelfCenterMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLFrictionMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLDamperMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLVibrateMax", 100, "ForceFeedback", 0, 100);
  config.Set("SDLConstForceThreshold", 30, "ForceFeedback", 0, 100);
#endif
  // Network. PortIn is the port of the network server (links between machines
  // and PRO-1000 SCSI TCP bridge). PortOut and AddressOut give the next
  // machine of the link.
  config.Set("Network", false, "Network");
  config.Set("SimulateNet", true, "Network");
  config["SimulateNet"].GetValue()->GetValueRange()->SetNote("Model 3 only");
  config.Set("PortIn", unsigned(NetProtocol::DEFAULT_PORT), "Network");
  config.Set("PortOut", unsigned(1971), "Network");
  config.Set<std::string>("AddressOut", "127.0.0.1", "Network", "", "");
  // Linked machines wait for each other at each frame. Model 3's net board
  // always waits.
  config.Set("NetFrameSync", true, "Network");
  config["NetFrameSync"].GetValue()->GetValueRange()->SetNote("Model 1, Model 2, System 32, System 22 and System 23 only");
  // Automatic link (NetAuto.h): the machines running the game find each other
  config.Set("NetAuto", false, "Network");
  config.Set("NetAutoWait", unsigned(10000), "Network", unsigned(2000), unsigned(120000));
  config.Set("NetAutoPort", unsigned(50766), "Network");
  config.Set<std::string>("NetAutoCard", "", "Network", "", "");
  // Score tables kept by a server (ScoreSync.h), off unless asked for: ScoreServer is "host:port"
  config.Set("ScoreSync", false, "Network");
  config.Set<std::string>("ScoreServer", "", "Network", "", "");
  config.Set<std::string>("ScoreCabinet", "", "Network", "", "");
  config.Set("ScoreTimeout", unsigned(3000), "Network", unsigned(500), unsigned(30000));

#ifdef SUPERMODEL_WIN32
  config.Set<std::string>("Outputs", "none", "Misc", "", "", { "none","win","net" });
  SetLabels("Outputs", { "None", "Windows messages", "Network (TCP/UDP)" });
#else
  config.Set<std::string>("Outputs", "none", "Misc", "", "", { "none","net" });
  SetLabels("Outputs", { "None", "Network (TCP/UDP)" });
#endif
  config.Set<bool>("OutputsWithLF", false, "Misc");
  config.Set<unsigned int>("OutputsTCPPort", 8000, "Misc", 1024, 65535);
  config.Set<unsigned int>("OutputsUDPBroadcastPort", 8001, "Misc", 1024, 65535);
  config.Set<bool>("DriveBoardNetReply", true, "Misc");
  config.Set<unsigned int>("TelemetryPort", 0, "Misc", 0, 65535);
  config.Set<std::string>("TelemetryForza", "", "Misc", "", "");

  config.Set("DumpMemory", false, "Misc");
  config.Set("DumpTextures", false, "Misc");
  config.Set("DumpPatchedROMs", false, "Misc");

  /*
   * Input sensitivity
   */
  config.Set<float>("InputDigitalSensitivity", DEFAULT_DIGITAL_SENSITIVITY, "Sensitivity", 1, 100);
  config.Set<float>("InputDigitalDecaySpeed", DEFAULT_DIGITAL_DECAYSPEED, "Sensitivity", 1, 200);
  config.Set<float>("InputKeySensitivity", DEFAULT_DIGITAL_SENSITIVITY, "Sensitivity", 1, 100);
  config.Set<float>("InputKeyDecaySpeed", DEFAULT_DIGITAL_DECAYSPEED, "Sensitivity", 1, 200);
  config.Set<float>("InputLeverSpeed", DEFAULT_LEVER_SPEED, "Sensitivity", 0.1f, 100);

  config.Set<unsigned>("InputMouseXDeadZone", DEFAULT_MSE_DEADZONE, "Sensitivity", 0, 99);
  config.Set<unsigned>("InputMouseYDeadZone", DEFAULT_MSE_DEADZONE, "Sensitivity", 0, 99);
  config.Set<unsigned>("InputMouseZDeadZone", DEFAULT_MSE_DEADZONE, "Sensitivity", 0, 99);

  // Joystick axes, for all joysticks (InputJoy<n>... settings for an individual joystick override these)
  static const char* joyAxisIds[] = { "X", "Y", "Z", "RX", "RY", "RZ", "S1", "S2" };
  for (const char* axis : joyAxisIds)
    config.Set<unsigned>(std::string("InputJoy") + axis + "DeadZone", DEFAULT_JOY_DEADZONE, "Sensitivity", 0, 99);
  for (const char* axis : joyAxisIds)
    config.Set<unsigned>(std::string("InputJoy") + axis + "Saturation", DEFAULT_JOY_SATURATION, "Sensitivity", 1, 200);

  /*
   * Controls
   */

  // Common
  config.Set<std::string>("InputStart1", "KEY_1,JOY1_BUTTON9", "Input", "", "");
  config.Set<std::string>("InputStart2", "KEY_2,JOY2_BUTTON9", "Input", "", "");
  config.Set<std::string>("InputCoin1", "KEY_3,JOY1_BUTTON10", "Input", "", "");
  config.Set<std::string>("InputCoin2", "KEY_4,JOY2_BUTTON10", "Input", "", "");
  config.Set<std::string>("InputServiceA", "KEY_5", "Input", "", "");
  config.Set<std::string>("InputServiceB", "KEY_7", "Input", "", "");
  config.Set<std::string>("InputTestA", "KEY_6", "Input", "", "");
  config.Set<std::string>("InputTestB", "KEY_8", "Input", "", "");

  // 4-way digital joysticks
  config.Set<std::string>("InputJoyUp", "KEY_UP,JOY1_UP", "Input", "", "");
  config.Set<std::string>("InputJoyDown", "KEY_DOWN,JOY1_DOWN", "Input", "", "");
  config.Set<std::string>("InputJoyLeft", "KEY_LEFT,JOY1_LEFT", "Input", "", "");
  config.Set<std::string>("InputJoyRight", "KEY_RIGHT,JOY1_RIGHT", "Input", "", "");
  config.Set<std::string>("InputJoyUp2", "JOY2_UP", "Input", "", "");
  config.Set<std::string>("InputJoyDown2", "JOY2_DOWN", "Input", "", "");
  config.Set<std::string>("InputJoyLeft2", "JOY2_LEFT", "Input", "", "");
  config.Set<std::string>("InputJoyRight2", "JOY2_RIGHT", "Input", "", "");

  // Fighting game buttons
  config.Set<std::string>("InputPunch", "KEY_A,JOY1_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputKick", "KEY_S,JOY1_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputGuard", "KEY_D,JOY1_BUTTON3", "Input", "", "");
  config.Set<std::string>("InputEscape", "KEY_F,JOY1_BUTTON4", "Input", "", "");
  config.Set<std::string>("InputPunch2", "JOY2_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputKick2", "JOY2_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputGuard2", "JOY2_BUTTON3", "Input", "", "");
  config.Set<std::string>("InputEscape2", "JOY2_BUTTON4", "Input", "", "");

  // Spikeout buttons
  config.Set<std::string>("InputShift", "KEY_A,JOY1_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputBeat", "KEY_S,JOY1_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputCharge", "KEY_D,JOY1_BUTTON3", "Input", "", "");
  config.Set<std::string>("InputJump", "KEY_F,JOY1_BUTTON4", "Input", "", "");

  // Virtua Striker buttons
  config.Set<std::string>("InputShortPass", "KEY_A,JOY1_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputLongPass", "KEY_S,JOY1_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputShoot", "KEY_D,JOY1_BUTTON3", "Input", "", "");
  config.Set<std::string>("InputShortPass2", "JOY2_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputLongPass2", "JOY2_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputShoot2", "JOY2_BUTTON3", "Input", "", "");

  // Steering wheel
  config.Set<std::string>("InputSteeringLeft", "KEY_LEFT", "Input", "", "");
  config.Set<std::string>("InputSteeringRight", "KEY_RIGHT", "Input", "", "");
  config.Set<std::string>("InputSteering", "JOY1_XAXIS", "Input", "", "");

  // Pedals
  config.Set<std::string>("InputAccelerator", "KEY_UP,JOY1_UP", "Input", "", "");
  config.Set<std::string>("InputBrake", "KEY_DOWN,JOY1_DOWN", "Input", "", "");

  // Up/down shifter manual transmission (all racers)
  config.Set<std::string>("InputGearShiftUp", "KEY_Y", "Input", "", "");
  config.Set<std::string>("InputGearShiftDown", "KEY_H", "Input", "", "");

  // 4-Speed manual transmission (Daytona 2, Sega Rally 2, Scud Race)
  config.Set<std::string>("InputGearShift1", "KEY_Q,JOY1_BUTTON5", "Input", "", "");
  config.Set<std::string>("InputGearShift2", "KEY_W,JOY1_BUTTON6", "Input", "", "");
  config.Set<std::string>("InputGearShift3", "KEY_E,JOY1_BUTTON7", "Input", "", "");
  config.Set<std::string>("InputGearShift4", "KEY_R,JOY1_BUTTON8", "Input", "", "");
  config.Set<std::string>("InputGearShiftN", "KEY_T", "Input", "", "");

  // VR4 view change buttons (Daytona 2, Le Mans 24, Scud Race)
  config.Set<std::string>("InputVR1", "KEY_A,JOY1_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputVR2", "KEY_S,JOY1_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputVR3", "KEY_D,JOY1_BUTTON3", "Input", "", "");
  config.Set<std::string>("InputVR4", "KEY_F,JOY1_BUTTON4", "Input", "", "");

  // Single view change button (Dirt Devils, ECA, Harley-Davidson, Sega Rally 2)
  config.Set<std::string>("InputViewChange", "KEY_A,JOY1_BUTTON1", "Input", "", "");

  // Handbrake (Sega Rally 2)
  config.Set<std::string>("InputHandBrake", "KEY_S,JOY1_BUTTON2", "Input", "", "");

  // Harley-Davidson controls
  config.Set<std::string>("InputRearBrake", "KEY_S,JOY1_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputMusicSelect", "KEY_D,JOY1_BUTTON3", "Input", "", "");

  // Virtual On macros
  config.Set<std::string>("InputTwinJoyTurnLeft", "KEY_Q,JOY1_RXAXIS_NEG", "Input", "", "");
  config.Set<std::string>("InputTwinJoyTurnRight", "KEY_W,JOY1_RXAXIS_POS", "Input", "", "");
  config.Set<std::string>("InputTwinJoyForward", "KEY_UP,JOY1_YAXIS_NEG", "Input", "", "");
  config.Set<std::string>("InputTwinJoyReverse", "KEY_DOWN,JOY1_YAXIS_POS", "Input", "", "");
  config.Set<std::string>("InputTwinJoyStrafeLeft", "KEY_LEFT,JOY1_XAXIS_NEG", "Input", "", "");
  config.Set<std::string>("InputTwinJoyStrafeRight", "KEY_RIGHT,JOY1_XAXIS_POS", "Input", "", "");
  config.Set<std::string>("InputTwinJoyJump", "KEY_E,JOY1_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputTwinJoyCrouch", "KEY_R,JOY1_BUTTON2", "Input", "", "");

  // Virtual On individual joystick mapping
  config.Set<std::string>("InputTwinJoyLeft1", "NONE", "Input", "", "");
  config.Set<std::string>("InputTwinJoyLeft2", "NONE", "Input", "", "");
  config.Set<std::string>("InputTwinJoyRight1", "NONE", "Input", "", "");
  config.Set<std::string>("InputTwinJoyRight2", "NONE", "Input", "", "");
  config.Set<std::string>("InputTwinJoyUp1", "NONE", "Input", "", "");
  config.Set<std::string>("InputTwinJoyUp2", "NONE", "Input", "", "");
  config.Set<std::string>("InputTwinJoyDown1", "NONE", "Input", "", "");
  config.Set<std::string>("InputTwinJoyDown2", "NONE", "Input", "", "");

  // Virtual On buttons
  config.Set<std::string>("InputTwinJoyShot1", "KEY_A,JOY1_BUTTON5", "Input", "", "");
  config.Set<std::string>("InputTwinJoyShot2", "KEY_S,JOY1_BUTTON6", "Input", "", "");
  config.Set<std::string>("InputTwinJoyTurbo1", "KEY_Z,JOY1_BUTTON7", "Input", "", "");
  config.Set<std::string>("InputTwinJoyTurbo2", "KEY_X,JOY1_BUTTON8", "Input", "", "");

  // Analog joystick (Star Wars Trilogy)
  config.Set<std::string>("InputAnalogJoyLeft", "KEY_LEFT", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyRight", "KEY_RIGHT", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyUp", "KEY_UP", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyDown", "KEY_DOWN", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyX", "JOY_XAXIS,MOUSE_XAXIS", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyY", "JOY_YAXIS,MOUSE_YAXIS", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyTrigger", "KEY_A,JOY_BUTTON1,MOUSE_LEFT_BUTTON", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyEvent", "KEY_S,JOY_BUTTON2,MOUSE_RIGHT_BUTTON", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyTrigger2", "KEY_D,JOY_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputAnalogJoyEvent2", "NONE", "Input", "", "");

  // Light guns (Lost World)
  config.Set<std::string>("InputGunLeft", "KEY_LEFT", "Input", "", "");
  config.Set<std::string>("InputGunRight", "KEY_RIGHT", "Input", "", "");
  config.Set<std::string>("InputGunUp", "KEY_UP", "Input", "", "");
  config.Set<std::string>("InputGunDown", "KEY_DOWN", "Input", "", "");
  config.Set<std::string>("InputGunX", "MOUSE_XAXIS,JOY1_XAXIS", "Input", "", "");
  config.Set<std::string>("InputGunY", "MOUSE_YAXIS,JOY1_YAXIS", "Input", "", "");
  config.Set<std::string>("InputTrigger", "KEY_A,JOY1_BUTTON1,MOUSE_LEFT_BUTTON", "Input", "", "");
  config.Set<std::string>("InputOffscreen", "KEY_S,JOY1_BUTTON2,MOUSE_RIGHT_BUTTON", "Input", "", "");
  config.Set<std::string>("InputAutoTrigger", "0", "Input", "", "");
  config.Set<std::string>("InputGunLeft2", "NONE", "Input", "", "");
  config.Set<std::string>("InputGunRight2", "NONE", "Input", "", "");
  config.Set<std::string>("InputGunUp2", "NONE", "Input", "", "");
  config.Set<std::string>("InputGunDown2", "NONE", "Input", "", "");
  config.Set<std::string>("InputGunX2", "JOY2_XAXIS", "Input", "", "");
  config.Set<std::string>("InputGunY2", "JOY2_YAXIS", "Input", "", "");
  config.Set<std::string>("InputTrigger2", "JOY2_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputOffscreen2", "JOY2_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputAutoTrigger2", "0", "Input", "", "");

  // Analog guns (Ocean Hunter, LA Machineguns)
  config.Set<std::string>("InputAnalogGunLeft", "KEY_LEFT", "Input", "", "");
  config.Set<std::string>("InputAnalogGunRight", "KEY_RIGHT", "Input", "", "");
  config.Set<std::string>("InputAnalogGunUp", "KEY_UP", "Input", "", "");
  config.Set<std::string>("InputAnalogGunDown", "KEY_DOWN", "Input", "", "");
  config.Set<std::string>("InputAnalogGunX", "MOUSE_XAXIS,JOY1_XAXIS", "Input", "", "");
  config.Set<std::string>("InputAnalogGunY", "MOUSE_YAXIS,JOY1_YAXIS", "Input", "", "");
  config.Set<std::string>("InputAnalogTriggerLeft", "KEY_A,JOY1_BUTTON1,MOUSE_LEFT_BUTTON", "Input", "", "");
  config.Set<std::string>("InputAnalogTriggerRight", "KEY_S,JOY1_BUTTON2,MOUSE_RIGHT_BUTTON", "Input", "", "");
  config.Set<std::string>("InputAnalogGunLeft2", "NONE", "Input", "", "");
  config.Set<std::string>("InputAnalogGunRight2", "NONE", "Input", "", "");
  config.Set<std::string>("InputAnalogGunUp2", "NONE", "Input", "", "");
  config.Set<std::string>("InputAnalogGunDown2", "NONE", "Input", "", "");
  config.Set<std::string>("InputAnalogGunX2", "NONE", "Input", "", "");
  config.Set<std::string>("InputAnalogGunY2", "NONE", "Input", "", "");
  config.Set<std::string>("InputAnalogTriggerLeft2", "NONE", "Input", "", "");
  config.Set<std::string>("InputAnalogTriggerRight2", "NONE", "Input", "", "");

  // Ski Champ controls
  config.Set<std::string>("InputSkiLeft", "KEY_LEFT", "Input", "", "");
  config.Set<std::string>("InputSkiRight", "KEY_RIGHT", "Input", "", "");
  config.Set<std::string>("InputSkiUp", "KEY_UP", "Input", "", "");
  config.Set<std::string>("InputSkiDown", "KEY_DOWN", "Input", "", "");
  config.Set<std::string>("InputSkiX", "JOY1_XAXIS", "Input", "", "");
  config.Set<std::string>("InputSkiY", "JOY1_YAXIS", "Input", "", "");
  config.Set<std::string>("InputSkiPollLeft", "KEY_A,JOY1_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputSkiPollRight", "KEY_S,JOY1_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputSkiSelect1", "KEY_Q,JOY1_BUTTON3", "Input", "", "");
  config.Set<std::string>("InputSkiSelect2", "KEY_W,JOY1_BUTTON4", "Input", "", "");
  config.Set<std::string>("InputSkiSelect3", "KEY_E,JOY1_BUTTON5", "Input", "", "");

  // Magical Truck Adventure controls
  config.Set<std::string>("InputMagicalLeverUp1", "KEY_UP", "Input", "", "");
  config.Set<std::string>("InputMagicalLeverDown1", "KEY_DOWN", "Input", "", "");
  config.Set<std::string>("InputMagicalLeverUp2", "NONE", "Input", "", "");
  config.Set<std::string>("InputMagicalLeverDown2", "NONE", "Input", "", "");
  config.Set<std::string>("InputMagicalLever1", "JOY1_YAXIS", "Input", "", "");
  config.Set<std::string>("InputMagicalLever2", "JOY2_YAXIS", "Input", "", "");
  config.Set<std::string>("InputMagicalPedal1", "KEY_A,JOY1_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputMagicalPedal2", "KEY_S,JOY2_BUTTON1", "Input", "", "");

  // Sega Bass Fishing / Get Bass controls
  config.Set<std::string>("InputFishingRodLeft", "KEY_LEFT", "Input", "", "");
  config.Set<std::string>("InputFishingRodRight", "KEY_RIGHT", "Input", "", "");
  config.Set<std::string>("InputFishingRodUp", "KEY_UP", "Input", "", "");
  config.Set<std::string>("InputFishingRodDown", "KEY_DOWN", "Input", "", "");
  config.Set<std::string>("InputFishingStickLeft", "KEY_A", "Input", "", "");
  config.Set<std::string>("InputFishingStickRight", "KEY_D", "Input", "", "");
  config.Set<std::string>("InputFishingStickUp", "KEY_W", "Input", "", "");
  config.Set<std::string>("InputFishingStickDown", "KEY_S", "Input", "", "");
  config.Set<std::string>("InputFishingRodX", "JOY1_XAXIS", "Input", "", "");
  config.Set<std::string>("InputFishingRodY", "JOY1_YAXIS", "Input", "", "");
  config.Set<std::string>("InputFishingStickX", "JOY1_RXAXIS", "Input", "", "");
  config.Set<std::string>("InputFishingStickY", "JOY1_RYAXIS", "Input", "", "");
  config.Set<std::string>("InputFishingReel", "KEY_SPACE,JOY1_ZAXIS_POS", "Input", "", "");
  config.Set<std::string>("InputFishingCast", "KEY_Z,JOY1_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputFishingSelect", "KEY_X,JOY1_BUTTON2", "Input", "", "");
  config.Set<std::string>("InputFishingTension", "KEY_T,JOY1_ZAXIS_NEG", "Input", "", "");

  // Throttle lever
  config.Set<std::string>("InputThrottleUp", "KEY_X", "Input", "", "");
  config.Set<std::string>("InputThrottleDown", "KEY_Z", "Input", "", "");
  config.Set<std::string>("InputThrottle", "JOY1_ZAXIS_POS", "Input", "", "");

  // Height lever
  config.Set<std::string>("InputHeightLeverUp", "KEY_X", "Input", "", "");
  config.Set<std::string>("InputHeightLeverDown", "KEY_Z", "Input", "", "");
  config.Set<std::string>("InputHeightLever", "JOY1_ZAXIS", "Input", "", "");

  // Desert Tank weapons
  config.Set<std::string>("InputDesertTankMachineGun", "KEY_U,JOY2_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputDesertTankCannon", "KEY_O,JOY2_BUTTON2", "Input", "", "");

  // 4 view change buttons (flight games)
  config.Set<std::string>("InputFlightView1", "KEY_Q", "Input", "", "");
  config.Set<std::string>("InputFlightView2", "KEY_W", "Input", "", "");
  config.Set<std::string>("InputFlightView3", "KEY_E", "Input", "", "");
  config.Set<std::string>("InputFlightView4", "KEY_R", "Input", "", "");

  // Second analog joystick
  config.Set<std::string>("InputAnalogJoy2Left", "KEY_J", "Input", "", "");
  config.Set<std::string>("InputAnalogJoy2Right", "KEY_L", "Input", "", "");
  config.Set<std::string>("InputAnalogJoy2Up", "KEY_I", "Input", "", "");
  config.Set<std::string>("InputAnalogJoy2Down", "KEY_K", "Input", "", "");
  config.Set<std::string>("InputAnalogJoy2X", "JOY2_XAXIS", "Input", "", "");
  config.Set<std::string>("InputAnalogJoy2Y", "JOY2_YAXIS", "Input", "", "");
  config.Set<std::string>("InputAnalogJoy2Trigger", "KEY_U,JOY2_BUTTON1", "Input", "", "");
  config.Set<std::string>("InputAnalogJoy2Trigger2", "KEY_O,JOY2_BUTTON2", "Input", "", "");



  return config;
}

static void Title(void)
{
  printf("Supermodel: A Sega Model Series Arcade Emulator (Version %s)\n", SupermodelVersion().c_str());
  puts("Copyright 2003-2026 by The Supermodel Team");
}

static void Help(void)
{
  Util::Config::Node defaultConfig = DefaultConfig();
  puts("Usage: Supermodel <romset> [options]");
  puts("ROM set must be a valid ZIP file containing a single game.");
  puts("");
  puts("General Options:");
  puts("  -?, -h, -help, --help   Print this help text");
  puts("  -version, --version     Print the version and quit");
  puts("  -list-games             List supported games and quit");
  puts("  -list-patches[=<game>]  List ROM patch sets and quit");
  puts("  -game=<name>            Game to load from a ROM set holding several (a MAME");
  puts("                          merged set: the parent and its clones)");
  puts("  -output-dat=<file>      Write a DAT file for ROM auditing tools and quit");
  printf("  -game-xml-file=<file>   ROM set definition file [Default: %s]\n", s_gameXMLFilePath.c_str());
  puts("  -game-xml-overlay-dir=<dir>");
  printf("                          ROM set definition overlays [Default: %s]\n", s_gameXMLOverlayPath.c_str());
  printf("  -log-output=<outputs>   Log output destination(s) [Default: %s]\n", s_logFilePath.c_str());
  puts("  -log-level=<level>      Logging threshold [Default: info]");
  puts("  -write-dir=<path>       Write everything (settings, NVRAM, save states, log)");
  puts("                          under this directory only [Default: none]");
  puts("  --set <section>.<key>=<value>");
  puts("                          Override a setting, as the cabinets' other emulators");
  puts("                          do (e.g., --set Display.ASPECT_RATIO=4:3_CROP); the key");
  puts("                          matches whatever its case and underscores; WIDTH and");
  puts("                          HEIGHT are the internal resolution (AUTO: the window's),");
  puts("                          FFB_DEVICE (AUTO or a joystick's name), FFB_STRENGTH (%)");
  puts("                          and FFB_INVERT the force feedback");
  puts("");
  puts("Core Options:");
  puts("  -ppc-frequency=<mhz>    PowerPC frequency (default varies by stepping)");
  puts("  -no-threads             Disable multi-threading entirely");
  puts("  -gpu-multi-threaded     Run graphics rendering in separate thread [Default]");
  puts("  -no-gpu-thread          Run graphics rendering in main thread");
  puts("  -idle-skip              Skip the main CPU's idle loops (Model 3 and System 23)");
  puts("                          [Default]");
  puts("  -no-idle-skip           Execute idle loops in full");
  puts("  -high-level-geometrizer  Model 1/2 only: simulate the geometrizer (fast)");
  puts("                          [Default]");
  puts("  -no-high-level-geometrizer  Model 1/2 only: run the geometrizer DSP programs");
  puts("                          (more accurate, slower; Model 2: 2B games only)");
  puts("  -load-state=<file>      Load save state after starting");
  puts("  -patches=<list>         Turn optional ROM patch sets on (+name) or off (-name)");
  puts("");
  puts("Video Options:");
  puts("  -res=<x>,<y>            Resolution [Default: 496,384]");
  puts("  -ss=<n>                 Supersampling (range 1-8)");
  puts("  -window-pos=<x>,<y>     Window position [Default: centered]");
  puts("  -window                 Windowed mode [Default]");
  puts("  -borderless             Windowed mode with no border");
  puts("  -fullscreen             Full screen mode");
  puts("  -borderless-fullscreen  Full screen in a borderless window at the desktop's");
  puts("                          resolution, without a video mode change");
  puts("  -wide-screen            Expand 3D field of view to screen width");
  puts("  -wide-bg                When wide-screen mode is enabled, also expand the 2D");
  puts("                          background layer to screen width");
  puts("  -stretch                Fit viewport to resolution, ignoring aspect ratio");
  puts("  -aspect-ratio=<r>       Frame the image is shown in, and how it fills it:");
  puts("                          ORIGINAL [Default], 4:3, 16:9 (letterbox), 4:3_STRETCH,");
  puts("                          16:9_STRETCH, 4:3_CROP, 16:9_CROP");
  puts("  -crop-position=<n>      Part a crop keeps (-100 left/top, 0 middle [Default],");
  puts("                          100 right/bottom)");
  puts("  -crop-barrel            Curve the cropped parts onto the edges instead of");
  puts("                          cutting them");
  puts("  -barrel-center=<n>      Middle shown undistorted, % of the frame [Default: 60]");
  puts("  -barrel-radius=<n>      Curvature radius, % of the frame [Default: 50]");
  puts("  -upscalemode=<n>        2D layer upscaling filter mode (range 0-3)");
  puts("  -crtcolors=<n>          CRT color emulation (range 0-5)");
  puts("  -transparency=<n>       Model 1/2, System 23 translucent polygons: 0=original");
  puts("                          (1x1 pixel checkerboard) [Default], 1=moire (native");
  puts("                          pixel checkerboard, scaled), 2=blend (System 23:");
  puts("                          original)");
  puts("  -no-throttle            Disable frame rate lock");
  puts("  -vsync                  Lock to vertical refresh rate [Default]");
  puts("  -no-vsync               Do not lock to vertical refresh rate");
  puts("  -true-hz                Use the original system refresh rate (57.524 Hz on");
  puts("                          Model 1/2/3, 60 Hz on System 32)");
  puts("  -show-fps               Display frame rate in window title bar");
  puts("  -crosshairs=<n>         Crosshairs configuration for gun games:");
  puts("                          0=none [Default], 1=P1 only, 2=P2 only, 3=P1 & P2");
  puts("  -crosshair-style=<s>    Crosshair style: vector or bmp. [Default: vector]");
#ifndef SUPERMODEL_OSX
  puts("  -new3d                  New 3D engine by Ian Curtis [Default]");
#endif
  puts("  -quad-rendering         Enable proper quad rendering [Default]");
  puts("  -no-quad-rendering      Render quads as triangles");
#ifndef SUPERMODEL_OSX
  puts("  -legacy3d               Legacy 3D engine (faster but less accurate)");
  puts("  -multi-texture          Use 8 texture maps for decoding (legacy engine)");
  puts("  -no-multi-texture       Decode to single texture (legacy engine) [Default]");
#endif
  puts("  -no-white-flash         Disables white flash when games disable 3D rendering");
#ifndef SUPERMODEL_OSX
  puts("  -vert-shader=<file>     Load Real3D vertex shader for 3D rendering (legacy");
  puts("                          engine)");
  puts("  -frag-shader=<file>     Load Real3D fragment shader for 3D rendering (legacy");
  puts("                          engine)");
#endif
  puts("  -print-gl-info          Print OpenGL driver information and quit");
  puts("");
  puts("Audio Options:");
  puts("  -sound-volume=<vol>     Volume of SCSP-generated sound in %, applies only");
  puts("                          when Digital Sound Board is present [Default: 100]");
  puts("  -music-volume=<vol>     Digital Sound Board volume in % [Default: 100]");
  puts("  -balance=<bal>          Relative front/rear balance in % [Default: 0]");
  puts("  -channels=<c>           Number of sound channels to use on host [Default: 4]");
  puts("  -flip-stereo            Swap left and right audio channels");
  puts("  -no-sound               Disable sound board emulation (sound effects)");
  puts("  -no-dsb                 Disable Digital Sound Board (MPEG music)");
  puts("");
  puts("Net Options:");
  puts("  -no-net                 Do not link machines [Default]");
  puts("  -net                    Link machines (Model 3 net board, Model 1, Model 2");
  puts("                          and System 32 communication boards, System 21, 22");
  puts("                          and 23 links)");
  puts("  -simulate-netboard      Simulate the net board (Model 3 only) [Default]");
  puts("  -emulate-netboard       Emulate the net board (Model 3 only; requires");
  puts("                          -no-threads)");
  printf("  -port=<n>, -port-in=<n> TCP port of this machine (links and PRO-1000)\n"
         "                          [Default: %u]\n", defaultConfig["PortIn"].ValueAs<unsigned>());
  printf("  -port-out=<n>           TCP port of the next machine [Default: %u]\n", defaultConfig["PortOut"].ValueAs<unsigned>());
  printf("  -address-out=<addr>     Address of the next machine [Default: %s]\n", defaultConfig["AddressOut"].ValueAs<std::string>().c_str());
  puts("  -net-frame-sync         Linked machines wait for each other at each frame");
  puts("                          [Default]");
  puts("  -no-net-frame-sync      Linked machines do not wait for each other (Model 3");
  puts("                          always waits)");
  puts("  -net-auto               Automatic link: the machines started with the game on\n"
       "                          the local network find each other (the first started\n"
       "                          is 1, the others join it during -net-auto-wait; those\n"
       "                          started later make another ring, one that comes back\n"
       "                          takes its place again); the\n"
       "                          NVRAM of machine k of n is <game>-link<k>-<n>.nv,\n"
       "                          else <game>-link<k>.nv");
  printf("  -net-auto-wait=<ms>     How long the first machine waits for the others\n"
         "                          [Default: %u]\n", defaultConfig["NetAutoWait"].ValueAs<unsigned>());
  printf("  -net-auto-port=<n>      UDP port the machines say they run on [Default: %u]\n", defaultConfig["NetAutoPort"].ValueAs<unsigned>());
  puts("  -net-auto-card=<a.b.c>  Network card whose address starts so [Default: the\n"
       "                          card with a gateway]");
  puts("  -score-sync             Keep the game's score tables with a score server (see\n"
       "                          README.txt): its best scores are in the game at its\n"
       "                          start, the new ones are sent to it");
  puts("  -no-score-sync          No score server, nothing is sent [Default]");
  puts("  -score-server=<h:port>  The score server; also turns -score-sync on");
  puts("  -score-cabinet=<name>   This machine's name for the score server");
  printf("  -score-timeout=<ms>     How long the start waits for the score server\n"
         "                          [Default: %u]\n", defaultConfig["ScoreTimeout"].ValueAs<unsigned>());
  puts("");
  puts("Input Options:");
  puts("  -force-feedback         Enable force feedback (DirectInput, XInput)");
  puts("  -simulate-driveboard    Simulate the drive board (wheel and joystick boards)");
  puts("  -emulate-driveboard     Emulate the drive board's Z80 [Default]");
  puts("  -config-inputs          Configure keyboards, mice, and game controllers");
#ifdef SUPERMODEL_WIN32
  printf("  -input-system=<s>       Input system [Default: %s]\n", defaultConfig["InputSystem"].ValueAs<std::string>().c_str());
  puts("  -background-input       Read joysticks in the background (DirectInput)");
  puts("  -no-background-input    Read joysticks only in the foreground [Default]");
  puts("  -background-keyboard    Read the keyboard in the background (DirectInput, Raw Input)");
  puts("  -no-background-keyboard Read the keyboard only in the foreground [Default]");
#endif
  puts("  -print-inputs           Prints current input configuration");
  puts("");
  puts("Output Options:");
  printf("  -outputs=<s>            Outputs [Default: %s]\n", defaultConfig["Outputs"].ValueAs<std::string>().c_str());
  puts("  -telemetry=<port>       Racing games' telemetry, JSON lines on this TCP port");
  puts("                          [Default: 0, none]");
  puts("  -telemetry-forza=<host:port>");
  puts("                          The same as Forza Data Out datagrams (UDP)");
  puts("");
  puts("Debug Options:");
  puts("  -dump-memory            Write memory regions to files on exit");
  puts("  -dump-textures          Write textures to bitmap image files on exit");
  puts("  -dump-patched-roms      Write the ROM files the game's ROM patches change to");
  puts("                          PatchedROMs/<ROM set>/, then exit");
#ifdef SUPERMODEL_DEBUGGER
  puts("  -disable-debugger       Completely disable debugger functionality");
  puts("  -enter-debugger         Enter debugger at start of emulation");
#endif // SUPERMODEL_DEBUGGER
#ifdef DEBUG
  puts("  -gfx-state=<file>       Produce graphics analysis for save state (works only");
  puts("                          with the legacy 3D engine and requires a");
  puts("                          GraphicsAnalysis directory to exist)");
#endif
  puts("");
}

/*
 * ApplySetOption():
 *
 * --set SECTION.KEY=VALUE, how the cabinets' front-end overrides a setting in
 * all its emulators. The key names a setting whatever its case and
 * underscores (ASPECT_RATIO is AspectRatio). The section is accepted but not
 * used: the command line overrides every section here. DISPLAY_MODE (WINDOW,
 * FULLSCREEN, BORDERLESS, each also with _STRETCH) sets FullScreen,
 * BorderlessFullScreen and Stretch; WIDTH and HEIGHT (AUTO or pixels) set
 * InternalWidth and InternalHeight, the internal resolution; FFB_DEVICE (AUTO
 * or a joystick's name), FFB_STRENGTH and FFB_INVERT set ForceFeedbackDevice,
 * ForceFeedbackGain and ForceFeedbackInvert.
 * An unknown key is reported and ignored, so that one command line suits all
 * the emulators.
 */
static bool ApplySetOption(Util::Config::Node *config, const std::string &assignment)
{
  size_t equals = assignment.find('=');
  if (equals == std::string::npos || equals == 0)
  {
    ErrorLog("'--set %s': SECTION.KEY=VALUE expected (e.g., '--set Display.ASPECT_RATIO=4:3_CROP').", assignment.c_str());
    return false;
  }
  std::string name = assignment.substr(0, equals);
  std::string value = assignment.substr(equals + 1);
  size_t dot = name.find('.');
  auto normalize = [](const std::string &s)
  {
    std::string n;
    for (char c : s)
    {
      if (c != '_' && !std::isspace(static_cast<unsigned char>(c)))
        n += char(std::tolower(static_cast<unsigned char>(c)));
    }
    return n;
  };
  std::string key = normalize(dot == std::string::npos ? name : name.substr(dot + 1));

  // A game's ROM patches (Patch_<patch>, Patch_<patch>_<option>) and the file of a region with several (ROM_<region>):
  // their names as given, read as the game's ROMs load
  std::string raw = Util::TrimWhiteSpace(dot == std::string::npos ? name : name.substr(dot + 1));
  std::string rawLower = Util::ToLower(raw);
  if (rawLower.rfind("patch_", 0) == 0 || rawLower.rfind("rom_", 0) == 0)
  {
    config->Set(raw, value);
    return true;
  }

  if (key == "displaymode")
  {
    std::string mode = Util::ToLower(Util::TrimWhiteSpace(value));
    bool stretch = mode.size() > 8 && mode.compare(mode.size() - 8, 8, "_stretch") == 0;
    std::string kind = stretch ? mode.substr(0, mode.size() - 8) : mode;
    if (kind != "window" && kind != "fullscreen" && kind != "borderless")
    {
      ErrorLog("'--set %s': DISPLAY_MODE is WINDOW, FULLSCREEN or BORDERLESS, each also with _STRETCH.", assignment.c_str());
      return false;
    }
    config->Set("FullScreen", kind != "window");
    if (kind != "window")
      config->Set("BorderlessFullScreen", kind == "borderless");
    config->Set("Stretch", stretch);
    return true;
  }

  // linuxloader's WIDTH and HEIGHT: the size the game's image is drawn at (AUTO: the size it has in the window)
  if (key == "width" || key == "height")
  {
    std::string size = Util::ToLower(Util::TrimWhiteSpace(value));
    unsigned pixels = 0;
    if (size != "auto" && (size.empty() || size.size() > 5 || size.find_first_not_of("0123456789") != std::string::npos || (pixels = unsigned(std::strtoul(size.c_str(), nullptr, 10))) == 0))
    {
      ErrorLog("'--set %s': WIDTH and HEIGHT are AUTO or a number of pixels.", assignment.c_str());
      return false;
    }
    config->Set(key == "width" ? "InternalWidth" : "InternalHeight", pixels);
    return true;
  }

  // linuxloader's force feedback names (FFB_DEVICE: AUTO or a joystick's name)
  if (key == "ffbdevice" || key == "ffbstrength" || key == "ffbinvert")
  {
    std::string trimmed = Util::TrimWhiteSpace(value);
    if (key == "ffbdevice")
      config->Set("ForceFeedbackDevice", Util::ToLower(trimmed) == "auto" ? std::string() : trimmed);
    else
      config->Set(key == "ffbstrength" ? "ForceFeedbackGain" : "ForceFeedbackInvert", trimmed);
    return true;
  }

  for (const auto &setting : DefaultConfig())
  {
    if (setting.IsLeaf() && normalize(setting.Key()) == key)
    {
      config->Set(setting.Key(), value);
      return true;
    }
  }
  ErrorLog("Ignoring '--set %s': Supermodel has no such setting.", assignment.c_str());
  return true;
}

struct ParsedCommandLine
{
  Util::Config::Node config = Util::Config::Node("CommandLine");
  std::vector<std::string> rom_files;
  std::string game;         // -game: the game to load from a zip file holding several
  bool error = false;
  bool print_help = false;
  bool list_games = false;
  std::optional<std::string> list_patches;  // empty string: all games
  std::string output_dat;
  bool print_gl_info = false;
  bool config_inputs = false;
  bool print_inputs = false;
  bool disable_debugger = false;
  bool enter_debugger = false;
#ifdef DEBUG
  std::string gfx_state;
#endif

  ParsedCommandLine()
  {
    // Logging is special: it is only parsed from the command line and
    // therefore, defaults are needed early
    config.Set("LogOutput", s_logFilePath.c_str());
    config.Set("LogLevel", "info");
  }
};

static ParsedCommandLine ParseCommandLine(int argc, char **argv)
{
  ParsedCommandLine cmd_line;
  static const std::map<std::string, std::string> valued_options
  { // -option=value
    { "-game-xml-file",         "GameXMLFile"             },
    { "-game-xml-overlay-dir",  "GameXMLOverlayDirectory" },
    { "-load-state",            "InitStateFile"           },
    { "-patches",               "Patches"                 },
    { "-ppc-frequency",         "PowerPCFrequency"        },
    { "-crosshairs",            "Crosshairs"              },
    { "-aspect-ratio",          "AspectRatio"             },
    { "-crop-position",         "CropPosition"            },
    { "-barrel-center",         "BarrelCenter"            },
    { "-barrel-radius",         "BarrelRadius"            },
    { "-crosshair-style",       "CrosshairStyle"          },
    { "-vert-shader",           "VertexShader"            },
    { "-frag-shader",           "FragmentShader"          },
    { "-sound-volume",          "SoundVolume"             },
    { "-music-volume",          "MusicVolume"             },
    { "-balance",               "Balance"                 },
    { "-channels", 	            "NbSoundChannels"         },
    { "-input-system",          "InputSystem"             },
    { "-outputs",               "Outputs"                 },
    { "-telemetry",             "TelemetryPort"           },
    { "-telemetry-forza",       "TelemetryForza"          },
    { "-port",                  "PortIn"                  },
    { "-port-in",               "PortIn"                  },
    { "-port-out",              "PortOut"                 },
    { "-address-out",           "AddressOut"              },
    { "-net-auto-wait",         "NetAutoWait"             },
    { "-net-auto-port",         "NetAutoPort"             },
    { "-net-auto-card",         "NetAutoCard"             },
    { "-score-cabinet",         "ScoreCabinet"            },
    { "-score-timeout",         "ScoreTimeout"            },
    { "-log-output",            "LogOutput"               },
    { "-log-level",             "LogLevel"                },
    { "-write-dir",             "WriteDirectory"          }   // taken at start-up (ResolveWriteDirectory)
  };
  static const std::map<std::string, std::pair<std::string, bool>> bool_options
  { // -option
    { "-threads",             { "MultiThreaded",    true } },
    { "-no-threads",          { "MultiThreaded",    false } },
    { "-gpu-multi-threaded",  { "GPUMultiThreaded", true } },
    { "-no-gpu-thread",       { "GPUMultiThreaded", false } },
    { "-idle-skip",           { "IdleSkip",         true } },
    { "-no-idle-skip",        { "IdleSkip",         false } },
    { "-high-level-geometrizer",    { "HighLevelGeometrizer", true } },
    { "-no-high-level-geometrizer", { "HighLevelGeometrizer", false } },
    { "-window",              { "FullScreen",       false } },
    { "-fullscreen",          { "FullScreen",       true } },
    { "-borderless",          { "BorderlessWindow", true } },
    { "-no-wide-screen",      { "WideScreen",       false } },
    { "-wide-screen",         { "WideScreen",       true } },
    { "-stretch",             { "Stretch",          true } },
    { "-crop-barrel",         { "CropBarrel",       true } },
    { "-no-crop-barrel",      { "CropBarrel",       false } },
    { "-no-stretch",          { "Stretch",          false } },
    { "-wide-bg",             { "WideBackground",   true } },
    { "-no-wide-bg",          { "WideBackground",   false } },
#ifndef SUPERMODEL_OSX
    { "-no-multi-texture",    { "MultiTexture",     false } },
    { "-multi-texture",       { "MultiTexture",     true } },
#endif
    { "-throttle",            { "Throttle",         true } },
    { "-no-throttle",         { "Throttle",         false } },
    { "-vsync",               { "VSync",            true } },
    { "-no-vsync",            { "VSync",            false } },
    { "-show-fps",            { "ShowFrameRate",    true } },
    { "-no-fps",              { "ShowFrameRate",    false } },
    { "-new3d",               { "New3DEngine",      true } },
    { "-quad-rendering",      { "QuadRendering",    true } },
    { "-no-quad-rendering",   { "QuadRendering",    false } },
#ifndef SUPERMODEL_OSX
    { "-legacy3d",            { "New3DEngine",      false } },
#endif
    { "-no-flip-stereo",      { "FlipStereo",       false } },
    { "-flip-stereo",         { "FlipStereo",       true } },
    { "-sound",               { "EmulateSound",     true } },
    { "-no-sound",            { "EmulateSound",     false } },
    { "-dsb",                 { "EmulateDSB",       true } },
    { "-no-dsb",              { "EmulateDSB",       false } },
    { "-no-white-flash",      { "NoWhiteFlash",     true } },
    { "-white-flash",         { "NoWhiteFlash",     false } },
    { "-net",                 { "Network",          true } },
    { "-no-net",              { "Network",          false } },
    { "-net-auto",            { "NetAuto",          true } },
    { "-no-net-auto",         { "NetAuto",          false } },
    { "-score-sync",          { "ScoreSync",        true } },
    { "-no-score-sync",       { "ScoreSync",        false } },
    { "-simulate-netboard",   { "SimulateNet",      true } },
    { "-emulate-netboard",    { "SimulateNet",      false } },
    { "-net-frame-sync",      { "NetFrameSync",     true } },
    { "-no-net-frame-sync",   { "NetFrameSync",     false } },
    { "-no-force-feedback",   { "ForceFeedback",    false } },
    { "-force-feedback",      { "ForceFeedback",    true } },
    { "-simulate-driveboard", { "SimulateDriveBoard", true } },
    { "-emulate-driveboard",  { "SimulateDriveBoard", false } },
    { "-ffb-enhanced",        { "FFBEnhanced",      true } },
    { "-no-ffb-enhanced",     { "FFBEnhanced",      false } },
    { "-ffb-enhanced-plus",   { "FFBEnhancedPlus",  true } },
    { "-no-ffb-enhanced-plus", { "FFBEnhancedPlus", false } },
    { "-ffb-srallyc-enhanced",  { "FFBSrallyc",       true } },
    { "-no-ffb-srallyc-enhanced", { "FFBSrallyc",     false } },
    { "-ffb-scud-enhanced",     { "FFBScud",          true } },
    { "-no-ffb-scud-enhanced",  { "FFBScud",          false } },
    { "-ffb-dirt-enhanced",     { "FFBDirt",          true } },
    { "-no-ffb-dirt-enhanced",  { "FFBDirt",          false } },
#ifdef SUPERMODEL_WIN32
    { "-background-input",    { "BackgroundInput",  true } },
    { "-no-background-input", { "BackgroundInput",  false } },
    { "-background-keyboard",    { "BackgroundKeyboard", true } },
    { "-no-background-keyboard", { "BackgroundKeyboard", false } },
#endif
    { "-dump-memory",         { "DumpMemory",       true } },
    { "-dump-textures",       { "DumpTextures",     true } },
    { "-dump-patched-roms",   { "DumpPatchedROMs",  true } },
  };
  for (int i = 1; i < argc; i++)
  {
    std::string arg(argv[i]);
    if (arg[0] == '-')
    {
      // First, check maps
      size_t idx_equals = arg.find_first_of('=');
      if (idx_equals != std::string::npos)
      {
        std::string option(arg.begin(), arg.begin() + idx_equals);
        std::string value(arg.begin() + idx_equals + 1, arg.end());
        if (value.empty())
        {
          ErrorLog("Argument to '%s' cannot be blank.", option.c_str());
          cmd_line.error = true;
          continue;
        }
        auto it = valued_options.find(option);
        if (it != valued_options.end())
        {
          const std::string &config_key = it->second;
          cmd_line.config.Set(config_key, value);
          continue;
        }
      }
      else
      {
        auto it = bool_options.find(arg);
        if (it != bool_options.end())
        {
          const std::string &config_key = it->second.first;
          bool value = it->second.second;
          cmd_line.config.Set(config_key, value);
          continue;
        }
        else if (valued_options.find(arg) != valued_options.end())
        {
          ErrorLog("'%s' requires an argument.", argv[i]);
          cmd_line.error = true;
          continue;
        }
      }
      // Fell through -- handle special cases
      if (arg == "-?" || arg == "-h" || arg == "-help" || arg == "--help")
        cmd_line.print_help = true;
      else if (arg == "-list-games" || arg == "-print-games"   /* (its former name) */)
        cmd_line.list_games = true;
      else if (arg.find("-game=") == 0)
        cmd_line.game = arg.substr(6);
      else if (arg.find("--write-dir=") == 0)
        ;   // taken at start-up (ResolveWriteDirectory), as -write-dir
      else if (arg.find("-score-server=") == 0)
      {
        cmd_line.config.Set("ScoreServer", arg.substr(arg.find('=') + 1));
        cmd_line.config.Set("ScoreSync", true);
      }
      else if (arg == "-borderless-fullscreen")
      {
        cmd_line.config.Set("FullScreen", true);
        cmd_line.config.Set("BorderlessFullScreen", true);
      }
      else if (arg == "--set" || arg.find("--set=") == 0)
      {
        if (arg == "--set" && i + 1 >= argc)
        {
          ErrorLog("'--set' requires SECTION.KEY=VALUE (e.g., '--set Display.ASPECT_RATIO=4:3_CROP').");
          cmd_line.error = true;
        }
        else if (!ApplySetOption(&cmd_line.config, arg == "--set" ? std::string(argv[++i]) : arg.substr(6)))
          cmd_line.error = true;
      }
      else if (arg == "-game")
      {
        ErrorLog("'-game' requires the name of a game (e.g., '-game=dayto2pe').");
        cmd_line.error = true;
      }
      else if (arg == "-list-patches")
        cmd_line.list_patches = "";
      else if (arg.find("-list-patches=") == 0)
        cmd_line.list_patches = arg.substr(arg.find('=') + 1);
      else if (arg.find("-output-dat=") == 0)
        cmd_line.output_dat = FileSystemPath::Native(arg.substr(arg.find('=') + 1));
      else if (arg == "-output-dat")
      {
        ErrorLog("'-output-dat' requires a file name.");
        cmd_line.error = true;
      }
      else if (arg == "-res" || arg.find("-res=") == 0)
      {
        std::vector<std::string> parts = Util::Format(arg).Split('=');
        if (parts.size() != 2)
        {ErrorLog("'-res' requires both a width and height (e.g., '-res=496,384').");
          cmd_line.error = true;
        }
        else
        {
          unsigned  x, y;
          if (2 == sscanf(&argv[i][4],"=%u,%u", &x, &y))
          {
            std::string xres = Util::Format() << x;
            std::string yres = Util::Format() << y;
            cmd_line.config.Set("XResolution", xres);
            cmd_line.config.Set("YResolution", yres);
          }
          else
          {
            ErrorLog("'-res' requires both a width and height (e.g., '-res=496,384').");
            cmd_line.error = true;
          }
        }
      }
      else if (arg == "-window-pos" || arg.find("-window-pos=") == 0)
      {
          std::vector<std::string> parts = Util::Format(arg).Split('=');
          if (parts.size() != 2)
          {
              ErrorLog("'-window-pos' requires both an X and Y position (e.g., '-window-pos=10,0').");
              cmd_line.error = true;
          }
          else
          {
              int xpos, ypos;
              if (2 == sscanf(&argv[i][11], "=%d,%d", &xpos, &ypos))
              {
                  cmd_line.config.Set("WindowXPosition", xpos);
                  cmd_line.config.Set("WindowYPosition", ypos);
              }
              else
              {
                  ErrorLog("'-window-pos' requires both an X and Y position (e.g., '-window-pos=10,0').");
                  cmd_line.error = true;
              }
          }
      }
      else if (arg == "-ss" || arg.find("-ss=") == 0) {

          std::vector<std::string> parts = Util::Format(arg).Split('=');

          if (parts.size() != 2)
          {
              ErrorLog("'-ss' requires an integer argument (e.g., '-ss=2').");
              cmd_line.error = true;
          }
          else {

              try {
                  int val = std::stoi(parts[1]);
                  val = std::clamp(val, 1, 8);

                  cmd_line.config.Set("Supersampling", val);
              }
              catch (...) {
                  ErrorLog("'-ss' requires an integer argument (e.g., '-ss=2').");
                  cmd_line.error = true;
              }
          }
      }
      else if (arg == "-crtcolors" || arg.find("-crtcolors=") == 0) {

          std::vector<std::string> parts = Util::Format(arg).Split('=');

          if (parts.size() != 2)
          {
              ErrorLog("'-crtcolors' requires an integer argument (e.g., '-crtcolors=1').");
              cmd_line.error = true;
          }
          else {

              try {
                  int val = std::stoi(parts[1]);
                  val = std::clamp(val, 0, 5);

                  cmd_line.config.Set("CRTcolors", val);
              }
              catch (...) {
                  ErrorLog("'-crtcolors' requires an integer argument (e.g., '-crtcolors=1').");
                  cmd_line.error = true;
              }
          }
      }
      else if (arg == "-transparency" || arg.find("-transparency=") == 0) {

          std::vector<std::string> parts = Util::Format(arg).Split('=');

          if (parts.size() != 2)
          {
              ErrorLog("'-transparency' requires an integer argument (e.g., '-transparency=2').");
              cmd_line.error = true;
          }
          else {

              try {
                  int val = std::stoi(parts[1]);
                  val = std::clamp(val, 0, 2);

                  cmd_line.config.Set("Transparency", val);
              }
              catch (...) {
                  ErrorLog("'-transparency' requires an integer argument (e.g., '-transparency=2').");
                  cmd_line.error = true;
              }
          }
      }
      else if (arg == "-upscalemode" || arg.find("-upscalemode=") == 0) {

          std::vector<std::string> parts = Util::Format(arg).Split('=');

          if (parts.size() != 2)
          {
              ErrorLog("'-upscalemode' requires an integer argument (e.g., '-upscalemode=1').");
              cmd_line.error = true;
          }
          else {

              try {
                  int val = std::stoi(parts[1]);
                  val = std::clamp(val, 0, 3);

                  cmd_line.config.Set("UpscaleMode", val);
              }
              catch (...) {
                  ErrorLog("'-upscalemode' requires an integer argument (e.g., '-upscalemode=1').");
                  cmd_line.error = true;
              }
          }
      }
      else if (arg == "-true-hz")
        cmd_line.config.Set("RefreshRate", RefreshRate::NATIVE);
      else if (arg == "-print-gl-info")
        cmd_line.print_gl_info = true;
      else if (arg == "-config-inputs")
        cmd_line.config_inputs = true;
      else if (arg == "-print-inputs")
        cmd_line.print_inputs = true;
#ifdef SUPERMODEL_DEBUGGER
      else if (arg == "-disable-debugger")
        cmd_line.disable_debugger = true;
      else if (arg == "-enter-debugger")
        cmd_line.enter_debugger = true;
#endif
#ifdef DEBUG
      else if (arg == "-gfx-state" || arg.find("-gfx-state=") == 0)
      {
        std::vector<std::string> parts = Util::Format(arg).Split('=');
        if (parts.size() != 2)
        {
          ErrorLog("'-gfx-state' requires a file name.");
          cmd_line.error = true;
        }
        else
          cmd_line.gfx_state = parts[1];
      }
#endif
      else
      {
        ErrorLog("Ignoring unrecognized option: %s", argv[i]);
        cmd_line.error = true;
      }
    }
    else
      cmd_line.rom_files.emplace_back(FileSystemPath::Native(arg));
  }
  return cmd_line;
}

/*
 * main(argc, argv):
 *
 * Program entry point.
 */
int main(int argc, char **argv)
{
  // Handled before anything else so that only the version is printed and nothing
  // is written to disk. The packaging scripts rely on this output.
  for (int i = 1; i < argc; i++)
  {
    if (!strcmp(argv[i], "-version") || !strcmp(argv[i], "--version"))
    {
      printf("Supermodel %s\n", SupermodelVersion().c_str());
      return 0;
    }
  }

  Agent::Init(argc, argv);
  Title();
  ResolveWriteDirectory(argc, argv);
  WriteDefaultConfigurationFileIfNotPresent();

  bool loadGUI = false;
  if (argc <= 1)
  {
    //Help();
    loadGUI = true;
  }

  // Before command line is parsed, console logging only
  SetLogger(std::make_shared<CConsoleErrorLogger>());

  // Load config and parse command line
  auto cmd_line = ParseCommandLine(argc, argv);
  if (cmd_line.error)
  {
    return 1;
  }
  PutLogFilesInWriteDirectory(cmd_line.config);

  if (loadGUI) {
      // Load up what settings we have so far. The complete file is passed to the GUI,
      // which edits only the global section and preserves any game-specific sections.
      // Editing the game-specific sections themselves is not supported atm but we can
      // look at this later.
      Util::Config::Node fileConfig("Global");
      Util::Config::FromINIFile(&fileConfig, SettingsFileToRead());

      cmd_line.rom_files = RunGUI(s_configFilePath, fileConfig, &cmd_line.game);

      if (cmd_line.rom_files.empty()) {
          return 0;
      }
  }

  // Create logger as specified by command line
  auto logger = CreateLogger(cmd_line.config);
  if (!logger)
  {
    ErrorLog("Unable to initialize logging system.");
    return 1;
  }
  SetLogger(logger);
  InfoLog("Supermodel Version %s", SupermodelVersion().c_str());
  InfoLog("Started as:");
  for (int i = 0; i < argc; i++)
    InfoLog("  argv[%d] = %s", i, argv[i]);
  if (FileSystemPath::HasWriteDirectory() && s_writeDirUnusable.empty())
    InfoLog("Write directory: %s (settings: %s)", FileSystemPath::GetWriteDirectory().c_str(), s_configFilePath.c_str());
  if (!s_writeDirError.empty())
    ErrorLog("%s", s_writeDirError.c_str());

  // Finish processing command line
  if (cmd_line.print_help)
  {
    Help();
    return 0;
  }
  if (cmd_line.print_gl_info)
  {
    // Use command line options so we can select the 3D engine for which to print GL info
    Util::Config::MergeINISections(&s_runtime_config, DefaultConfig(), cmd_line.config);

    // We must exit after this because CreateGLScreen() is used
    PrintGLInfo(true, false, false);
    return 0;
  }

#ifdef DEBUG
  s_gfxStatePath.assign(cmd_line.gfx_state);
#endif
  bool list_games = cmd_line.list_games;
  bool list_patches = cmd_line.list_patches.has_value();
  bool output_dat = !cmd_line.output_dat.empty();
  bool rom_specified = !cmd_line.rom_files.empty();
  if (!rom_specified && !list_games && !list_patches && !output_dat && !cmd_line.config_inputs && !cmd_line.print_inputs)
  {
    ErrorLog("No ROM file specified.");
    return 0;
  }

  // Load game and resolve run-time config
  Game game;
  ROMSet rom_set;

  Util::Config::Node fileConfig("Global");
  {
    Util::Config::Node fileConfigWithDefaults("Global");
    Util::Config::Node config3("Global");
    Util::Config::Node config4("Global");
    Util::Config::FromINIFile(&fileConfig, SettingsFileToRead());
    s_settingsReadFrom = SettingsFileToRead();
    Util::Config::MergeINISections(&fileConfigWithDefaults, DefaultConfig(), fileConfig); // apply .ini file's global section over defaults
    Util::Config::MergeINISections(&config3, fileConfigWithDefaults, cmd_line.config);    // apply command line overrides
    if (rom_specified || list_games || list_patches || output_dat)
    {
      std::string xml_file = FileSystemPath::Native(config3["GameXMLFile"].ValueAs<std::string>());
      std::string overlay_dir = FileSystemPath::Native(config3["GameXMLOverlayDirectory"].ValueAs<std::string>());
      GameLoader loader(xml_file, overlay_dir);
      if (list_games)
      {
        PrintGameList(xml_file, loader.GetGames());
        return 0;
      }
      if (list_patches)
        return PrintPatchSets(xml_file, overlay_dir, loader.GetGames(), *cmd_line.list_patches) ? 1 : 0;
      if (output_dat)
      {
        if (WriteDATFile(cmd_line.output_dat, loader))
          return 1;
        printf("Wrote %s.\n", cmd_line.output_dat.c_str());
        return 0;
      }
      // The game's ROM patches turned on (Assets/Patches/<ROM set>, Patch_<patch> = true), applied as its ROMs load
      s_commandLineConfig = cmd_line.config;
      loader.SetRomPatcher([&](const std::string &gameName) { return MakeRomPatcher(fileConfig, cmd_line.config, gameName); });
      // The file of a region with several (ROM_<region>: ECA's drive board program)
      loader.SetGameSetting([&](const std::string &gameName, const std::string &key)
      {
        return EarlyGameSetting(fileConfig, cmd_line.config, gameName, key);
      });
      if (loader.Load(&game, &rom_set, *cmd_line.rom_files.begin(), cmd_line.game))
        return 1;
      s_romZip = *cmd_line.rom_files.begin();
      if (auto patcher = loader.RomPatcher())
      {
        s_appliedRomPatches = patcher->Applied();
        s_romPatchErrors = patcher->Errors();
      }
      // -dump-patched-roms: the patched files written, then nothing more
      if (const Util::Config::Node *dump = cmd_line.config.TryGet("DumpPatchedROMs"); dump && dump->Exists() && dump->ValueAs<bool>())
      {
        std::string message;
        bool written = DumpPatchedROMs(s_romZip, game.name, &message);
        printf("%s.\n", message.c_str());
        return written ? 0 : 1;
      }
      FileSystemPath::SetGame(game.name);   // with a write directory, the folder of the game's files

      Util::Config::MergeINISections(&config4, config3, fileConfig[game.name]);   // apply game-specific config

      // The common settings, the command line's included (its values are not this game's own)
      {
        Util::Config::Node common("Global");
        Util::Config::MergeINISections(&common, config4, cmd_line.config);
        Agent::AdjustConfig(common);   // and the agent mode's (as below)
        for (auto it = common.begin(); it != common.end(); ++it)
        {
          if (it->IsLeaf() && it->Exists())
            s_commonValues[it->Key()] = it->ValueAs<std::string>();
        }
      }

      // The game's own settings file (<game>.ini beside Supermodel.ini), as hikaruloader's: the settings that differ
      // for this game, read over the common ones (an older complete copy of the common file works the same). Saved
      // where the common one is (the write directory, if any)
      std::string gameSettings = FileSystemPath::GetReadPath(FileSystemPath::Config, game.name + ".ini");
      s_gameSettingsPath = FileSystemPath::GetWritePath(FileSystemPath::Config) + game.name + ".ini";
      std::error_code ec;
      if (std::filesystem::exists(gameSettings, ec))
      {
        Util::Config::Node gameConfig("Global"), layered("Global"), layeredGame("Global");
        Util::Config::FromINIFile(&gameConfig, gameSettings);
        Util::Config::MergeINISections(&layered, config4, gameConfig);
        Util::Config::MergeINISections(&layeredGame, layered, gameConfig[game.name]);
        config4 = layeredGame;
        s_settingsReadFrom = gameSettings;
        s_gameSettingsFile = true;
        InfoLog("Settings read from '%s' over the common ones: this game's own.", gameSettings.c_str());
      }
    }
    else
      config4 = config3;
    Util::Config::MergeINISections(&s_runtime_config, config4, cmd_line.config);  // apply command line overrides once more
  }
  Agent::AdjustConfig(s_runtime_config);
  LogConfig(s_runtime_config);
  if (rom_specified)
    GameLoader::ApplyPatchSets(&rom_set, game, s_runtime_config["Patches"].ValueAs<std::string>());

  // Initialize SDL (individual subsystems get initialized later)
  if (SDL_Init(0) != 0)
  {
    ErrorLog("Unable to initialize SDL: %s\n", SDL_GetError());
    return 1;
  }

  // Flag as DPI-aware, otherwise the window content might be scaled by some graphics drivers
  SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "system");

  // Begin initializing various subsystems...
  int exitCode = 0;
  IEmulator *Emu = nullptr;
  std::shared_ptr<CNetServer> netServer;
  std::shared_ptr<CInputSystem> InputSystem;
  CInputs *Inputs = nullptr;
  COutputs *Outputs = nullptr;
  COutputs *emuOutputs = nullptr;  // the outputs the emulator sets: in agent mode, the agent's recorder (its own)
  std::unique_ptr<CConsoleInput> consoleInput;  // must outlive emulator and debugger
#ifdef SUPERMODEL_DEBUGGER
  std::shared_ptr<Debugger::CSupermodelDebugger> Debugger;
#endif // SUPERMODEL_DEBUGGER
  std::string selectedInputSystem = s_runtime_config["InputSystem"].ValueAs<std::string>();

  aaValue = s_runtime_config["Supersampling"].ValueAs<int>();
  CRTcolors = (CRTcolor)s_runtime_config["CRTcolors"].ValueAs<int>();

  // Automatic link: the other machines found, the ring made of them. Before
  // the window, so a launcher's screen stays shown while the machines wait.
  if (rom_specified && game.netboard_present && s_runtime_config["NetAuto"].ValueAs<bool>())
  {
    const bool lastFirst = game.platform == Game::PLATFORM_MODEL2;
    NetAutoResult link = NetAutoFind(game.name, s_runtime_config["PortIn"].ValueAs<unsigned>(), s_runtime_config["NetAutoPort"].ValueAs<unsigned>(),
      s_runtime_config["NetAutoWait"].ValueAs<unsigned>(), s_runtime_config["NetAutoCard"].ValueAs<std::string>(), lastFirst,
      [](const std::string &text)
      {
        printf("\r%-78s", text.c_str());
        fflush(stdout);
        return true;
      });
    printf("\n");
    s_netAutoRan = true;
    s_runtime_config.Get("Network").SetValue(link.linked);
    if (link.linked)
    {
      s_runtime_config.Get("PortIn").SetValue(link.portIn);
      s_runtime_config.Get("PortOut").SetValue(link.nextPort);
      s_runtime_config.Get("AddressOut").SetValue(link.nextAddress);
      s_nvramSuffixes = { Util::Format() << "-link" << link.number << "-" << link.count, Util::Format() << "-link" << link.number };
    }
  }

  // Create a window
  xRes = 496;
  yRes = 384;
  if (Result::OKAY != CreateGLScreen(s_runtime_config["New3DEngine"].ValueAs<bool>(), s_windowTitle, false, &xOffset, &yOffset, &xRes, &yRes, &totalXRes, &totalYRes, false, false))
  {
    exitCode = 1;
    goto Exit;
  }

  // Create Crosshair
  s_crosshair = new CCrosshair(s_runtime_config);
  if (s_crosshair->Init() != Result::OKAY)
  {
      ErrorLog("Unable to load bitmap crosshair texture\n");
      exitCode = 1;
      goto Exit;
  }

  // Create input system
  if (selectedInputSystem == "sdl")
    InputSystem = std::shared_ptr<CInputSystem>(new CSDLInputSystem(s_runtime_config, false));
  else if (selectedInputSystem == "sdlgamepad")
    InputSystem = std::shared_ptr<CInputSystem>(new CSDLInputSystem(s_runtime_config, true));
#ifdef SUPERMODEL_WIN32
  else if (selectedInputSystem == "dinput")
    InputSystem = std::shared_ptr<CInputSystem>(new CDirectInputSystem(s_runtime_config, s_window, false, false));
  else if (selectedInputSystem == "xinput")
    InputSystem = std::shared_ptr<CInputSystem>(new CDirectInputSystem(s_runtime_config, s_window, false, true));
  else if (selectedInputSystem == "rawinput")
    InputSystem = std::shared_ptr<CInputSystem>(new CDirectInputSystem(s_runtime_config, s_window, true, false));
#endif // SUPERMODEL_WIN32
  else
  {
    ErrorLog("Unknown input system: %s\n", selectedInputSystem.c_str());
    exitCode = 1;
    goto Exit;
  }

  // Create inputs from input system (configuring them if required)
  Inputs = new CInputs(InputSystem);
  if (!Inputs->Initialize())
  {
    ErrorLog("Unable to initalize inputs.\n");
    exitCode = 1;
    goto Exit;
  }

  // NOTE: fileConfig is passed so that the global section is used for input settings
  // and because this function may write out a new config file, which must preserve
  // all sections. We don't want to pollute the output with built-in defaults.
  if (ConfigureInputs(Inputs, &fileConfig, &s_runtime_config, game, cmd_line.config_inputs) != Result::OKAY)
  {
    exitCode = 1;
    goto Exit;
  }

  if (cmd_line.print_inputs)
  {
    Inputs->PrintInputs(NULL);
    InputSystem->PrintSettings();
  }

  if (!rom_specified)
    goto Exit;

  // Create outputs
  {
    std::string outputs = s_runtime_config["Outputs"].ValueAs<std::string>();
    if (outputs == "none")
      Outputs = NULL;
    else if (outputs == "net")
    {
        CNetOutputs* netOutputs = new CNetOutputs();
        if (s_runtime_config["OutputsWithLF"].ValueAs<bool>())
            netOutputs->SetFrameEnding(std::string("\r\n"));
        netOutputs->SetTcpPort(s_runtime_config["OutputsTCPPort"].ValueAs<unsigned int>());
        netOutputs->SetUdpBroadcastPort(s_runtime_config["OutputsUDPBroadcastPort"].ValueAs<unsigned int>());
        netOutputs->SetDriveBoardReply(s_runtime_config["DriveBoardNetReply"].ValueAs<bool>());
        Outputs = (COutputs*)netOutputs;
#ifdef SUPERMODEL_WIN32
    } else if (outputs == "win") {
      Outputs = new CWinOutputs();
#endif // SUPERMODEL_WIN32
    }
    else
    {
      ErrorLog("Unknown outputs: %s\n", outputs.c_str());
      exitCode = 1;
      goto Exit;
    }
  }

  // Initialize outputs. If they cannot start (the network outputs' TCP port taken by another program, often another
  // Supermodel), the game runs without them, once the user has been told: a message box until OK is clicked, a
  // warning in the log only in agent mode, which another program drives
  if (Outputs != NULL && !Outputs->Initialize())
  {
    std::string outputs = s_runtime_config["Outputs"].ValueAs<std::string>();
    std::string message = outputs == "net"
      ? Util::Format() << "The network outputs could not start: TCP port " << s_runtime_config["OutputsTCPPort"].ValueAs<unsigned>()
        << " is already in use, perhaps by another Supermodel or another program.\n\n"
           "The game will run without network outputs (lamps, force feedback and other outputs sent over the network)."
      : Util::Format() << "The outputs (" << outputs << ") could not start.\n\nThe game will run without outputs.";
    ErrorLog("Unable to initialize outputs: running without them.");
    if (!Agent::Enabled())
      SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, "Supermodel: outputs unavailable", message.c_str(), s_window);
    delete Outputs;
    Outputs = NULL;
  }

  // Network server: for the net board, and for the programs that connect to
  // the PRO-1000. If it cannot listen, emulation continues. The net board's
  // link starts it once its handlers are registered: started here, it would
  // refuse a machine that connects while the game loads.
  if (game.platform == Game::PLATFORM_PRO1000 || (game.netboard_present && s_runtime_config["Network"].ValueAs<bool>()))
  {
    netServer = std::make_shared<CNetServer>(s_runtime_config["PortIn"].ValueAs<unsigned>(), "Supermodel " + SupermodelVersion() + " (" + game.name + ")");
    if (game.platform == Game::PLATFORM_PRO1000)
      netServer->Start();
  }

  // Console input is created only when something reads it: the emulated
  // machine's serial console (PRO-1000) and/or the debugger
  {
    bool needConsoleInput = game.platform == Game::PLATFORM_PRO1000;
#ifdef SUPERMODEL_DEBUGGER
    needConsoleInput |= !cmd_line.disable_debugger;
#endif // SUPERMODEL_DEBUGGER
    if (needConsoleInput)
      consoleInput = std::make_unique<CConsoleInput>();
  }

  // In agent mode, the outputs go through the agent's recorder; Outputs stays the one deleted at exit. The in-game
  // menu's Outputs page shows their values
  emuOutputs = Agent::WrapOutputs(Outputs);
  GameMenu::SetOutputs(emuOutputs);

  // Create emulator for the appropriate platform
#ifdef DEBUG
  if (!s_gfxStatePath.empty())
    Emu = new CModel3GraphicsState(s_runtime_config, s_gfxStatePath);
  else
#endif
  if (game.platform == Game::PLATFORM_PRO1000)
    Emu = new CPro1000(s_runtime_config, consoleInput ? consoleInput->CreateInput() : nullptr, netServer);
  else if (game.platform == Game::PLATFORM_MODEL1)
    Emu = new CModel1(s_runtime_config, Inputs, emuOutputs, netServer);
  else if (game.platform == Game::PLATFORM_MODEL2)
    Emu = new CModel2(s_runtime_config, Inputs, emuOutputs, netServer);
  else if (game.platform == Game::PLATFORM_SYSTEM32)
    Emu = new CSystem32(s_runtime_config, Inputs, emuOutputs, netServer);
  else if (game.platform == Game::PLATFORM_NAMCOSYSTEM22)
    Emu = new CNamcoSystem22(s_runtime_config, Inputs, emuOutputs, netServer);
  else if (game.platform == Game::PLATFORM_NAMCOSYSTEM21 && game.stepping == Game::Stepping::NAMCOSYSTEM21_WINRUN)
    Emu = new CNamcoSystem21WinRun(s_runtime_config, Inputs, emuOutputs, netServer);
  else if (game.platform == Game::PLATFORM_NAMCOSYSTEM21)
    Emu = new CNamcoSystem21(s_runtime_config, Inputs, emuOutputs, netServer);
  else if (game.platform == Game::PLATFORM_NAMCOSYSTEM23)
    Emu = new CNamcoSystem23(s_runtime_config, Inputs, emuOutputs, netServer);
  else
    Emu = new CModel3(s_runtime_config, Inputs, emuOutputs, netServer);

#ifdef SUPERMODEL_DEBUGGER
  // Create Supermodel debugger unless debugging is disabled
  if (!cmd_line.disable_debugger)
  {
    Debugger = std::make_shared<Debugger::CSupermodelDebugger>(Emu, Inputs, logger);
    if (consoleInput)
      Debugger->AttachConsoleInput(consoleInput->CreateInput());
    // If -enter-debugger option was set force debugger to break straightaway
    if (cmd_line.enter_debugger)
      Debugger->ForceBreak(true);
  }
  // Fire up Supermodel with debugger
  exitCode = Supermodel(game, &rom_set, Emu, Inputs, emuOutputs, Debugger);
#else
  // Fire up Supermodel
  exitCode = Supermodel(game, &rom_set, Emu, Inputs, emuOutputs);
#endif // SUPERMODEL_DEBUGGER
  // The other machines of the ring still send to this one: nothing is received any more once the net board, which
  // knows their messages, is gone
  if (netServer)
    netServer->Stop();
  delete Emu;

Exit:
  netServer.reset();
  NetAutoStop();
  delete Inputs;
  delete Outputs;
  delete s_crosshair;
  DestroyGLScreen();
  SDL_Quit();

  if (exitCode)
    InfoLog("Program terminated due to an error.");
  else
    InfoLog("Program terminated normally.");

  return exitCode;
}

