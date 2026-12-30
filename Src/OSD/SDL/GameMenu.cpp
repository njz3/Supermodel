/**
 ** Supermodel
 ** A Sega Model 3 Arcade Emulator.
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
 * GameMenu.cpp
 *
 * The in-game menu, drawn with Dear ImGui over the game's last frame in the
 * game's own window and OpenGL context (created the first time it opens).
 * Keyboard navigation for a cabinet without a mouse: arrows, Space or Enter,
 * Escape to close; Page Up and Page Down scroll the game's notes. Its Display
 * and Controls pages follow linuxloader's (and windowsloader's), whose
 * Controls page is organised as Flycast's.
 */

#include "GameMenu.h"
#include "Game.h"
#include "Main.h"
#include "Version.h"
#include "OSD/Outputs.h"
#include "OSD/RefreshRate.h"
#include "Model1/Model1Outputs.h"
#include "Model2/Model2Outputs.h"
#include "Graphics/AspectRatio.h"
#include "Inputs/Inputs.h"
#include "Inputs/Input.h"
#include "Inputs/InputSystem.h"
#include "Inputs/InputTypes.h"
#include "Model3/GamePatches.h"
#include "Model3/IEmulator.h"
#include "Model3/DriveBoard/DriveBoard.h"
#include "RomPatches.h"
#include "Util/NewConfig.h"
#include "Util/Format.h"
#include "../Pkgs/imgui/imgui.h"
#include "../Pkgs/imgui/imgui_impl_sdl2.h"
#include <cstring>
#include "../Pkgs/imgui/imgui_impl_opengl3.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <vector>

namespace GameMenu
{
  namespace
  {
    struct Note
    {
      enum class Kind { Heading, Paragraph, Bullet };
      Kind kind;
      std::string text;
    };

    bool s_initialized = false;
    bool s_open = false;
    bool s_closeRequested = false;
    unsigned s_changes = 0;
    Action s_action = Action::None;
    std::string s_status;
    int s_cursor = SDL_ENABLE;    // the mouse cursor's visibility before it opened
    bool s_ownControllers = false;  // SDL's game controller subsystem started for the menu
    bool s_selectPage = false;

    // A notification over the game (Notify): shown for its time from its first frame
    std::string s_noticeTitle, s_noticeText;
    float s_noticeSeconds = 0.0f;
    Uint64 s_noticeStart = 0;     // SDL_GetTicks64() at its first frame, 0 before
    Page s_page = Page::Game;
    std::string s_logFile;        // the About page's

    // The Display page
    struct Size
    {
      unsigned width, height;
    };
    std::vector<Size> s_resolutions;            // the screen's modes and Model 3 multiples that fit it, smallest first
    unsigned s_renderWidth = 0, s_renderHeight = 0;

    // The Controls page: the device whose page is shown, and the input being bound to one of its inputs
    struct Device
    {
      enum class Kind { Keyboard, Mouse, Joystick };
      Kind kind = Kind::Keyboard;
      int index = 0;                            // the joystick's, from 0
      std::string name;
    };
    CInputs *s_inputs = nullptr;
    Device s_device;
    bool s_mappingRequest = false;              // its page opens at the next frame
    bool s_mappingOpen = false;
    bool s_mappingClose = false;                // Escape closes it
    bool s_capturing = false;
    bool s_captureAdd = false;    // Add: the input read joins the device's ones instead of replacing them
    std::shared_ptr<CInput> s_captureInput;
    std::vector<std::string> s_changedBindings;

    // The Game page
    IEmulator *s_emulator = nullptr;                          // its game patches
    std::vector<std::pair<std::string, std::string>> s_patchChanges;  // setting, value
    std::vector<RomPatches::Patch> s_romPatches;              // the game's ROM patches (read with SetGame)
    bool s_dumpRequested = false;                             // "Write the patched ROM files" clicked
    std::vector<std::pair<std::string, std::string>> s_info;  // label, value
    std::vector<std::string> s_noteNames;                     // the game's ROM set, then its parent's
    std::string s_notesFile;
    std::vector<Note> s_notes;

    // The Outputs page
    Game s_game;
    COutputs *s_outputs = nullptr;
  }

  static std::string Trim(const std::string &s)
  {
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
      return std::string();
    return s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
  }

  static std::string Lower(std::string s)
  {
    for (char &c : s)
      c = char(std::tolower((unsigned char)c));
    return s;
  }

  // The notes of the first of the names that a section of the file is for (all its sections, in order). The format:
  // a section [name] or [name1, name2, ...] for those ROM sets; then paragraphs, separated by blank lines; "## Title"
  // a heading, "- text" a bullet point, a line that follows without a blank line continues the paragraph or point;
  // ";" at the start of a line a comment
  static std::vector<Note> ReadNotes(const std::string &file, const std::vector<std::string> &names)
  {
    struct Section
    {
      std::vector<std::string> names;
      std::vector<std::string> lines;
    };
    std::vector<Section> sections;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line))
    {
      std::string text = Trim(line);
      if (text.size() >= 2 && text.front() == '[' && text.back() == ']')
      {
        sections.emplace_back();
        std::istringstream list(text.substr(1, text.size() - 2));
        for (std::string name; std::getline(list, name, ',');)
          sections.back().names.push_back(Lower(Trim(name)));
      }
      else if (!sections.empty() && (text.empty() || text[0] != ';'))
        sections.back().lines.push_back(text);
    }

    for (const std::string &name : names)
    {
      std::vector<Note> notes;
      for (const Section &section : sections)
      {
        if (name.empty() || std::find(section.names.begin(), section.names.end(), Lower(name)) == section.names.end())
          continue;
        bool open = false;  // the last note goes on with the next line
        for (const std::string &text : section.lines)
        {
          if (text.empty())
            open = false;
          else if (text.compare(0, 3, "## ") == 0)
          {
            notes.push_back({ Note::Kind::Heading, Trim(text.substr(3)) });
            open = false;
          }
          else if (text.compare(0, 2, "- ") == 0)
          {
            notes.push_back({ Note::Kind::Bullet, Trim(text.substr(2)) });
            open = true;
          }
          else if (open)
            notes.back().text += " " + text;
          else
          {
            notes.push_back({ Note::Kind::Paragraph, text });
            open = true;
          }
        }
      }
      if (!notes.empty())
        return notes;
    }
    return std::vector<Note>();
  }

  void SetGame(const Game &game, const std::string &notesFile)
  {
    static const char *kDriveBoards[] = { "None", "Wheel", "Joystick", "Ski", "Billboard" };

    s_info.clear();
    s_info.push_back({ "Title", game.version.empty() ? game.title : game.title + " (" + game.version + ")" });
    s_info.push_back({ "ROM set", game.parent.empty() ? game.name : game.name + " (clone of " + game.parent + ")" });
    if (!game.manufacturer.empty() || game.year)
    {
      std::string made = game.manufacturer;
      if (game.year)
        made += (made.empty() ? "" : ", ") + std::to_string(game.year);
      s_info.push_back({ "Made by", made });
    }
    s_info.push_back({ "Hardware", Game::SteppingName(game.stepping) });
    if (unsigned(game.driveboard_type) < sizeof(kDriveBoards) / sizeof(kDriveBoards[0]))
      s_info.push_back({ "Drive board", kDriveBoards[game.driveboard_type] });
    s_info.push_back({ "Network board", game.netboard_present ? "Yes (to link cabinets)" : "No" });

    s_noteNames = { game.name, game.parent };
    s_notesFile = notesFile;
    s_notes.clear();
    s_game = game;
    s_romPatches = RomPatches::Read(RomPatchFolder(game.name));
    s_dumpRequested = false;
  }

  void SetOutputs(COutputs *outputs)
  {
    s_outputs = outputs;
  }

  void SetInputs(CInputs *inputs)
  {
    s_inputs = inputs;
  }

  void SetEmulator(IEmulator *emulator)
  {
    s_emulator = emulator;
  }

  std::vector<std::pair<std::string, std::string>> TakePatchChanges()
  {
    std::vector<std::pair<std::string, std::string>> changes;
    changes.swap(s_patchChanges);
    return changes;
  }

  bool TakeDumpRequest()
  {
    bool requested = s_dumpRequested;
    s_dumpRequested = false;
    return requested;
  }

  void AddGameInfo(const std::string &label, const std::string &value)
  {
    s_info.push_back({ label, value });
  }

  void SetLogFile(const std::string &path)
  {
    s_logFile = path;
  }

  void SetRenderSize(unsigned width, unsigned height)
  {
    s_renderWidth = width;
    s_renderHeight = height;
  }

  // The resolutions offered: the modes of the window's screen, and Model 3's 496 x 384 times 1 to 4 that fit it
  static void ListResolutions(SDL_Window *window)
  {
    s_resolutions.clear();
    int display = std::max(0, SDL_GetWindowDisplayIndex(window));
    SDL_DisplayMode desktop{};
    bool known = SDL_GetDesktopDisplayMode(display, &desktop) == 0;
    for (int i = 0; i < SDL_GetNumDisplayModes(display); i++)
    {
      SDL_DisplayMode mode;
      if (SDL_GetDisplayMode(display, i, &mode) == 0 && mode.w > 0 && mode.h > 0)
        s_resolutions.push_back({ unsigned(mode.w), unsigned(mode.h) });
    }
    for (unsigned n = 1; n <= 4; n++)
    {
      if (!known || (496 * n <= unsigned(desktop.w) && 384 * n <= unsigned(desktop.h)))
        s_resolutions.push_back({ 496 * n, 384 * n });
    }
    std::sort(s_resolutions.begin(), s_resolutions.end(), [](const Size &a, const Size &b)
    {
      return a.width != b.width ? a.width < b.width : a.height < b.height;
    });
    s_resolutions.erase(std::unique(s_resolutions.begin(), s_resolutions.end(), [](const Size &a, const Size &b)
    {
      return a.width == b.width && a.height == b.height;
    }), s_resolutions.end());
  }

  static void EndCapture()
  {
    if (s_capturing && s_inputs)
      s_inputs->GetInputSystem()->EndMappingRead();
    s_capturing = false;
    s_captureInput = nullptr;
  }

  bool IsCapturing()
  {
    return s_capturing;
  }

  // Sized for the window: legible on a cabinet's 1080p or 4K screen; again when the window changes (display mode)
  static void Scale(float windowHeight)
  {
    static float scaledFor = 0.0f;
    if (windowHeight == scaledFor)
      return;
    scaledFor = windowHeight;
    float scale = std::max(1.0f, windowHeight / 720.0f);
    ImGuiStyle &style = ImGui::GetStyle();
    style = ImGuiStyle();
    ImGui::StyleColorsDark();
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
  }

  // ImGui set up for the window, once: for the menu, or a notification
  static bool Initialize(SDL_Window *window)
  {
    if (s_initialized)
      return true;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.IniFilename = nullptr;
    io.Fonts->AddFontDefaultVector();
    if (!ImGui_ImplSDL2_InitForOpenGL(window, SDL_GL_GetCurrentContext()))
    {
      ImGui::DestroyContext();
      return false;
    }
    if (!ImGui_ImplOpenGL3_Init("#version 410"))
    {
      ImGui_ImplSDL2_Shutdown();
      ImGui::DestroyContext();
      return false;
    }
    s_initialized = true;
    return true;
  }

  // The notification, in the top left corner, while its time runs (counted from its first frame); false once over
  static bool DrawNotice()
  {
    if (s_noticeTitle.empty())
      return false;
    Uint64 now = SDL_GetTicks64();
    if (s_noticeStart == 0)
      s_noticeStart = now;
    if (now - s_noticeStart > Uint64(s_noticeSeconds * 1000.0f))
    {
      s_noticeTitle.clear();
      return false;
    }
    const ImGuiIO &io = ImGui::GetIO();
    float margin = ImGui::GetFontSize();
    ImGui::SetNextWindowPos(ImVec2(margin, margin), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.85f);
    ImGui::Begin("##notice", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs |
                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
    ImGui::PushTextWrapPos(io.DisplaySize.x - 4.0f * margin);
    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f), "%s", s_noticeTitle.c_str());
    ImGui::TextUnformatted(s_noticeText.c_str());
    ImGui::PopTextWrapPos();
    ImGui::End();
    return true;
  }

  void Notify(const std::string &title, const std::string &text, float seconds)
  {
    s_noticeTitle = title;
    s_noticeText = text;
    s_noticeSeconds = seconds;
    s_noticeStart = 0;
  }

  void DrawNotification()
  {
    if (s_open || s_noticeTitle.empty())
      return;
    SDL_Window *window = SDL_GL_GetCurrentWindow();
    if (window == nullptr || !Initialize(window))
    {
      s_noticeTitle.clear();
      return;
    }
    // ImGui's backend sets the mouse pointer at each frame: not for a notification, which leaves it as the game has it
    // (HideCursor)
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    Scale(io.DisplaySize.y);
    ImGui::NewFrame();
    DrawNotice();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  }

  bool Open(SDL_Window *window)
  {
    if (!Initialize(window))
      return false;

    int width = 0, height = 0;
    SDL_GetWindowSize(window, &width, &height);
    Scale(float(height));

    s_cursor = SDL_ShowCursor(SDL_QUERY);
    SDL_ShowCursor(SDL_ENABLE);
    // A gamepad drives the menu as hikaruloader's (D-pad, A, B; LB and RB change page): SDL's game controllers, opened
    // by ImGui's backend while the menu is open only (the input system may be DirectInput, which keeps the wheels)
    if (SDL_WasInit(SDL_INIT_GAMECONTROLLER) == 0 && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0)
      s_ownControllers = true;
    ImGui_ImplSDL2_SetGamepadMode(ImGui_ImplSDL2_GamepadMode_AutoAll);
    s_open = true;
    s_closeRequested = false;
    s_status.clear();
    ListResolutions(window);
    if (!s_notesFile.empty())
      s_notes = ReadNotes(s_notesFile, s_noteNames);  // each time: changes to the file show without a restart
    return true;
  }

  void SelectPage(Page page)
  {
    s_page = page;
    s_selectPage = true;
  }

  void Close()
  {
    if (!s_open)
      return;
    EndCapture();
    s_mappingRequest = false;
    s_open = false;
    SDL_ShowCursor(s_cursor);
    ImGui_ImplSDL2_SetGamepadMode(ImGui_ImplSDL2_GamepadMode_Manual, nullptr, 0);   // closes the gamepads it opened
    if (s_ownControllers)
    {
      SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
      s_ownControllers = false;
    }
  }

  bool IsOpen()
  {
    return s_open;
  }

  bool CloseRequested()
  {
    return s_closeRequested;
  }

  bool ProcessEvents()
  {
    bool running = true;
    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
      if (e.type == SDL_QUIT)
        running = false;
      const bool escape = e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE;
      if (s_capturing)
      {
        // An input being bound: Escape cancels; the keys (the mouse's buttons and moves) pressed for it are not the
        // menu's. Their releases still go to the menu, which saw them pressed before
        if (escape)
        {
          if (!e.key.repeat)
            EndCapture();
          continue;
        }
        bool key = e.type == SDL_KEYDOWN || e.type == SDL_TEXTINPUT;
        bool mouse = e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL;
        if ((key && s_device.kind == Device::Kind::Keyboard) || (mouse && s_device.kind == Device::Kind::Mouse))
          continue;
      }
      else if (escape && !e.key.repeat)
      {
        // Escape closes a device's page, else the menu, unless it closes a list first
        if (s_mappingOpen && !ImGui::IsPopupOpen("##reset"))
        {
          s_mappingClose = true;
          continue;
        }
        if (!ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId))
        {
          s_closeRequested = true;
          continue;
        }
      }
      ImGui_ImplSDL2_ProcessEvent(&e);
    }
    return running;
  }

  static int Slider(Util::Config::Node &config, const char *label, const char *key, int fallback, int min, int max, const char *format)
  {
    int value = std::clamp(config[key].ValueAsDefault<int>(fallback), min, max);
    if (ImGui::SliderInt(label, &value, min, max, format))
    {
      config.Set(key, value);
      s_changes |= ChangeLayout;
    }
    return value;
  }

  static void Wrapped(const char *text)
  {
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", text);
    ImGui::PopTextWrapPos();
  }

  static void DrawDisplayPage(Util::Config::Node &config);
  static void DrawEnhancedForceFeedback(Util::Config::Node &config);
  static void DrawSrallycEnhanced(Util::Config::Node &config);
  static void DrawScudEnhanced(Util::Config::Node &config);
  static void DrawDirtEnhanced(Util::Config::Node &config);

  // --- What the game sends on the outputs (CModel3::WriteInputs, CBillBoard, CNetOutputs), as linuxloader shows it

  namespace
  {
    struct OutputLine
    {
      std::string name, type, meaning, value;
    };

    // The lamps each game lights on its lamp port (CModel3::WriteInputs, register 0x14; Model 2's I/O port F; Model 1's
    // I/O board byte 0F), bit 0 first, as seen in its attract mode and in a race with each view button pressed in turn
    // (the gun games: with each gun fired); nullptr: that bit never lit. A lamp's use is
    // given only where it is known (the start lamp blinks with "press start", Daytona USA 2's VR buttons light their
    // own); the others say where they lit. The games not listed were not checked: no lamp is shown for them
    struct GameLamps
    {
      const char *game;   // the ROM set, or its clones' parent
      const char *bits[8];
    };

    const char kStart[] = "Start button lamp";
    const char kInAttract[] = "Lamp, lit in the attract mode";
    const char kInRace[] = "Lamp, lit in the race";
    const GameLamps kGameLamps[] =
    {
      { "daytona2", { nullptr, nullptr, kStart, "VR1 view button lamp", "VR2 view button lamp", "VR3 view button lamp", "VR4 view button lamp", kInAttract } },
      { "dayto2pe", { nullptr, nullptr, kStart, "VR1 view button lamp", "VR2 view button lamp", "VR3 view button lamp", "VR4 view button lamp", kInAttract } },
      { "scud",     { nullptr, nullptr, kStart, nullptr, nullptr, kInRace, nullptr, kInAttract } },
      { "srally2",  { nullptr, nullptr, kStart, kInRace, nullptr, nullptr, nullptr, kInAttract } },
      { "lemans24", { nullptr, nullptr, kStart, nullptr, nullptr, nullptr, nullptr, kInAttract } },
      { "dirtdvls", { nullptr, nullptr, kStart, kInRace, nullptr, nullptr, nullptr, nullptr } },
      { "eca",      { nullptr, nullptr, kStart, kInRace, kInRace, kInRace, kInRace, "Lamp" } },
      { "harley",   { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, "Lamp, lit in the attract mode and the race" } },
      // Model 1 (Model1Outputs.cpp)
      { "vr",       { nullptr, nullptr, nullptr, "VR1 view button lamp", "VR2 view button lamp", "VR3 view button lamp", "VR4 view button lamp", kInAttract } },
      { "vf",       { nullptr, nullptr, "Player 1 start button lamp", "Player 2 start button lamp", nullptr, nullptr, nullptr, nullptr } },
      { "swa",      { nullptr, nullptr, kStart, nullptr, nullptr, nullptr, "Lamp, lit in the game", nullptr } },
      // Model 2 gun games: the guns' motors (Model2Outputs.cpp)
      { "gunblade", { nullptr, nullptr, nullptr, "Player 2 start button lamp", "Player 1 gun motor (on while it fires)", "Player 2 gun motor (on while it fires)", nullptr, nullptr } },
      { "bel",      { nullptr, nullptr, nullptr, nullptr, "Player 1 gun motor (on while it fires)", "Player 2 gun motor (on while it fires)", nullptr, nullptr } },
    };

    // The lamp port's bits sent as outputs of their own
    const EOutputs kLampOutputs[8] = { OutputUnknown, OutputUnknown, OutputLampStart, OutputLampView1, OutputLampView2,
                                       OutputLampView3, OutputLampView4, OutputLampLeader };
  }

  static const GameLamps *FindGameLamps(const Game &game)
  {
    for (const GameLamps &lamps : kGameLamps)
    {
      if (game.name == lamps.game || game.parent == lamps.game)
        return &lamps;
    }
    return nullptr;
  }

  void DrawOutputsTable(const Util::Config::Node &config, const Game &game, COutputs *outputs, bool inGame)
  {
    ImGui::TextUnformatted("What this game sends");
    if (game.name.empty())
    {
      ImGui::TextDisabled("Select a game in the list to see its outputs.");
      return;
    }
    const bool network = config["Outputs"].ValueAsDefault<std::string>("none") == "net";
    auto value = [outputs](EOutputs output)
    {
      if (outputs == nullptr || !outputs->HasValue(output))
        return std::string("-");
      char text[8];
      snprintf(text, sizeof(text), (output == OutputM3ffb || output == OutputM2ffb) ? "%02X" : "%u", unsigned(outputs->GetValue(output)));
      return std::string(text);
    };

    std::vector<OutputLine> lines;
    lines.push_back({ "mame_start", "text", "The game's name, the first line a client gets", outputs ? game.name : "-" });
    lines.push_back({ "tcp", "number", "The TCP port, in the UDP broadcast announce",
                      outputs && network ? std::to_string(config["OutputsTCPPort"].ValueAsDefault<unsigned>(8000)) : "-" });
    lines.push_back({ "pause", "0 or 1", "1 while the emulation is paused", value(OutputPause) });

    // The cabinet's lamps, those this game lights
    if (const GameLamps *lamps = FindGameLamps(game))
    {
      lines.push_back({ "RawLamps", "byte, 0 to 255", "The lamp port, one bit per lamp (the lines below)", value(OutputRawLamps) });
      for (int bit = 2; bit < 8; bit++)
      {
        if (lamps->bits[bit])
          lines.push_back({ COutputs::GetOutputName(kLampOutputs[bit]), "0 or 1",
                            std::string(lamps->bits[bit]) + " (bit " + std::to_string(bit) + ")", value(kLampOutputs[bit]) });
      }
    }

    // The game state the Model 1 and Model 2 games keep in RAM: credits, the gun games' ammo and life, and what is made
    // from them (Model2Outputs.cpp)
    const GameRAMOutputs *state = FindModel2RAMOutputs(game.name);
    if (!state)
      state = FindModel1RAMOutputs(game.name);
    if (state)
    {
      for (const GameRAMValue *v = state->values; v->output != OutputUnknown; v++)
        lines.push_back({ COutputs::GetOutputName(v->output), "number, 0 to 255", v->meaning, value(v->output) });
      if (const char *recoil = RecoilMeaning(*state))
      {
        lines.push_back({ "P1_CtmRecoil", "0 or 1", std::string("Player 1's gun: ") + recoil, value(OutputP1CtmRecoil) });
        lines.push_back({ "P2_CtmRecoil", "0 or 1", std::string("Player 2's gun: ") + recoil, value(OutputP2CtmRecoil) });
      }
      if (const char *damaged = DamagedMeaning(*state))
      {
        lines.push_back({ "P1_Damaged", "0 or 1", std::string("Player 1: ") + damaged, value(OutputP1Damaged) });
        lines.push_back({ "P2_Damaged", "0 or 1", std::string("Player 2: ") + damaged, value(OutputP2Damaged) });
      }
    }

    // The drive board's commands, for a game that has one
    const char *board = nullptr;
    switch (game.driveboard_type)
    {
    case Game::DRIVE_BOARD_WHEEL:     board = "The force feedback board's commands"; break;
    case Game::DRIVE_BOARD_JOYSTICK:  board = "The joystick board's commands"; break;
    case Game::DRIVE_BOARD_SKI:       board = "The ski board's commands"; break;
    case Game::DRIVE_BOARD_MOTION:    board = "The motion board's commands"; break;
    case Game::DRIVE_BOARD_BILLBOARD: board = "The bill board's commands"; break;
    default: break;
    }
    if (board)
    {
      lines.push_back({ "RawDrive", "byte, 0 to 255", std::string(board) + ", one line each, up to 4 per frame", value(OutputRawDrive) });
      const bool model2 = game.stepping == Game::Stepping::MODEL2 || game.stepping == Game::Stepping::MODEL2A ||
                          game.stepping == Game::Stepping::MODEL2B || game.stepping == Game::Stepping::MODEL2C;
      const EOutputs hexOutput = model2 ? OutputM2ffb : OutputM3ffb;
      lines.push_back({ COutputs::GetOutputName(hexOutput), "hex, 00 to FF", "The same byte in hexadecimal (BackForceFeeder's raw mode)", value(hexOutput) });
    }

    // The fighting games' bill board: the win counters above the cabinet, 7-segment digits (bits hgfedcba, 0 lights)
    if (game.driveboard_type == Game::DRIVE_BOARD_BILLBOARD)
    {
      lines.push_back({ "BillDigit1", "byte, 0 to 255", "Player 1's first digit (segments, 0 lights)", value(OutputBill1) });
      lines.push_back({ "BillDigit2", "byte, 0 to 255", "Player 1's second digit (segments, 0 lights)", value(OutputBill2) });
      lines.push_back({ "BillDigit3", "byte, 0 to 255", "Player 2's first digit (segments, 0 lights)", value(OutputBill3) });
      lines.push_back({ "BillDigit4", "byte, 0 to 255", "Player 2's second digit (segments, 0 lights)", value(OutputBill4) });
      lines.push_back({ "BillDigit5", "byte, 0 to 255", "Its lamps: bit 0 player 1, bit 1 player 2 (0 lights)", value(OutputBill5) });
    }

    lines.push_back({ "mame_stop", "1", "When the game exits", "-" });

    const float height = ImGui::GetTextLineHeightWithSpacing() * 10.5f;
    const ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter |
                                  ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable;
    if (ImGui::BeginTable("##outputs", 4, flags, ImVec2(0.0f, height)))
    {
      ImGui::TableSetupScrollFreeze(0, 1);  // the header stays
      ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableSetupColumn("Meaning", ImGuiTableColumnFlags_WidthStretch);
      ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableHeadersRow();
      for (const OutputLine &line : lines)
      {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextUnformatted(line.name.c_str());
        ImGui::TableSetColumnIndex(1);
        ImGui::TextUnformatted(line.type.c_str());
        ImGui::TableSetColumnIndex(2);
        ImGui::TextUnformatted(line.meaning.c_str());
        ImGui::SetItemTooltip("%s", line.meaning.c_str());  // whole, when the column cuts it
        ImGui::TableSetColumnIndex(3);
        ImGui::TextUnformatted(line.value.c_str());
      }
      ImGui::EndTable();
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("Each line goes as \"name = value\" on the TCP port, at each change (m3ffb and m2ffb in hexadecimal, the others "
                        "in decimal); a client that connects gets every known value first. Value: the last sent.");
    if (!inGame)
      ImGui::TextDisabled("The values show in the in-game menu (Tab), on its Outputs page, while the game runs.");
    else if (outputs == nullptr)
      ImGui::TextDisabled("The values show while the outputs are on (Misc > Outputs in the launcher, or -outputs=net, "
                          "from the next start).");
    ImGui::PopTextWrapPos();
  }

  static void DrawOutputsPage(const Util::Config::Node &config)
  {
    const std::string mode = config["Outputs"].ValueAsDefault<std::string>("none");
    if (mode == "net")
      ImGui::Text("Network outputs on: TCP port %u, UDP announce port %u", config["OutputsTCPPort"].ValueAsDefault<unsigned>(8000),
                  config["OutputsUDPBroadcastPort"].ValueAsDefault<unsigned>(8001));
    else if (mode == "win")
      ImGui::TextUnformatted("Outputs on, as Windows messages");
    else
      ImGui::TextUnformatted("Outputs off");
    ImGui::Spacing();
    DrawOutputsTable(config, s_game, s_outputs, true);
  }

  // --- The ROM patches (RomPatches.h): each patch on or off, its options (on or off, or one of their values), saved
  // at once in the game's section; applied as the ROMs load, from the game's next start

  static std::string Setting(const Util::Config::Node &config, const std::string &key)
  {
    const Util::Config::Node *node = config.TryGet(key);
    return node && node->Exists() ? node->ValueAs<std::string>() : std::string();
  }

  static void SetRomPatchSetting(Util::Config::Node &config, const std::string &key, const std::string &value)
  {
    if (Setting(config, key) == value)
      return;
    config.Set(key, value);
    s_patchChanges.emplace_back(key, value);
  }

  static const RomPatches::Patch *FindRomPatch(const std::string &name)
  {
    for (const RomPatches::Patch &patch : s_romPatches)
    {
      if (patch.name == name)
        return &patch;
    }
    return nullptr;
  }

  // A patch turned on: the patches it needs too, those it conflicts with off; turned off: those needing it off too
  static void SetRomPatchOn(Util::Config::Node &config, const RomPatches::Patch &patch, bool on, int depth = 0)
  {
    if (depth > 16)
      return;
    SetRomPatchSetting(config, RomPatches::PatchKey(patch), on ? "true" : "false");
    for (const RomPatches::Patch &other : s_romPatches)
    {
      bool needed = std::find(patch.requires.begin(), patch.requires.end(), other.name) != patch.requires.end();
      bool needs = std::find(other.requires.begin(), other.requires.end(), patch.name) != other.requires.end();
      bool conflict = std::find(patch.conflicts.begin(), patch.conflicts.end(), other.name) != patch.conflicts.end() ||
                      std::find(other.conflicts.begin(), other.conflicts.end(), patch.name) != other.conflicts.end();
      bool otherOn = RomPatches::IsTrue(Setting(config, RomPatches::PatchKey(other)));
      if (on && needed && !otherOn)
        SetRomPatchOn(config, other, true, depth + 1);
      else if (on && conflict && otherOn)
        SetRomPatchOn(config, other, false, depth + 1);
      else if (!on && needs && otherOn)
        SetRomPatchOn(config, other, false, depth + 1);
    }
  }

  // An option on or off, the same way within its patch (a choice's options count as on away from their default)
  static void SetRomOptionOn(Util::Config::Node &config, const RomPatches::Patch &patch, const RomPatches::Option &option,
                             const std::string &value, int depth = 0)
  {
    if (depth > 16)
      return;
    SetRomPatchSetting(config, RomPatches::OptionKey(patch, option), value);
    bool on = option.IsChoice() ? value != option.defaultValue : value == "true";
    for (const RomPatches::Option &other : patch.options)
    {
      bool needed = std::find(option.requires.begin(), option.requires.end(), other.name) != option.requires.end();
      bool needs = std::find(other.requires.begin(), other.requires.end(), option.name) != other.requires.end();
      bool conflict = std::find(option.conflicts.begin(), option.conflicts.end(), other.name) != option.conflicts.end() ||
                      std::find(other.conflicts.begin(), other.conflicts.end(), option.name) != other.conflicts.end();
      std::string otherValue = RomPatches::OptionValue(other, Setting(config, RomPatches::OptionKey(patch, other)));
      bool otherOn = other.IsChoice() ? otherValue != other.defaultValue : otherValue == "true";
      if (other.IsChoice())
      {
        if ((!on && needs && otherOn) || (on && conflict && otherOn))
          SetRomOptionOn(config, patch, other, other.defaultValue, depth + 1);
        continue;
      }
      if (on && needed && !otherOn)
        SetRomOptionOn(config, patch, other, "true", depth + 1);
      else if ((on && conflict && otherOn) || (!on && needs && otherOn))
        SetRomOptionOn(config, patch, other, "false", depth + 1);
    }
  }

  static std::string Names(const std::vector<std::string> &names, bool patches)
  {
    std::string text;
    for (const std::string &name : names)
    {
      const RomPatches::Patch *patch = patches ? FindRomPatch(name) : nullptr;
      text += (text.empty() ? "" : ", ") + (patch ? patch->title : name);
    }
    return text;
  }

  static void DrawRomPatches(Util::Config::Node &config)
  {
    if (s_romPatches.empty())
      return;
    ImGui::SeparatorText("ROM patches");
    ImGui::PushTextWrapPos(0.0f);
    for (const RomPatches::Patch &patch : s_romPatches)
    {
      ImGui::PushID(patch.name.c_str());
      if (!patch.error.empty())
      {
        ImGui::TextDisabled("%s: %s (%s)", patch.title.c_str(), patch.error.c_str(), patch.path.c_str());
        ImGui::PopID();
        continue;
      }
      bool on = RomPatches::IsTrue(Setting(config, RomPatches::PatchKey(patch)));
      if (ImGui::Checkbox(patch.title.c_str(), &on))
        SetRomPatchOn(config, patch, on);
      ImGui::Indent();
      if (!patch.description.empty())
        ImGui::TextDisabled("%s", patch.description.c_str());
      if (!patch.requires.empty())
        ImGui::TextDisabled("Needs: %s", Names(patch.requires, true).c_str());
      if (!patch.conflicts.empty())
        ImGui::TextDisabled("Not with: %s", Names(patch.conflicts, true).c_str());
      ImGui::BeginDisabled(!on);
      for (const RomPatches::Option &option : patch.options)
      {
        ImGui::PushID(option.name.c_str());
        std::string value = RomPatches::OptionValue(option, Setting(config, RomPatches::OptionKey(patch, option)));
        if (option.IsChoice())
        {
          auto current = std::find_if(option.values.begin(), option.values.end(), [&](const RomPatches::Value &v) { return v.name == value; });
          ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16);
          if (ImGui::BeginCombo(option.title.c_str(), current != option.values.end() ? current->title.c_str() : value.c_str()))
          {
            for (const RomPatches::Value &v : option.values)
            {
              if (ImGui::Selectable(v.title.c_str(), v.name == value))
                SetRomOptionOn(config, patch, option, v.name);
              if (!v.description.empty())
                ImGui::SetItemTooltip("%s", v.description.c_str());
            }
            ImGui::EndCombo();
          }
          if (current != option.values.end() && !current->description.empty())
          {
            ImGui::Indent();
            ImGui::TextDisabled("%s", current->description.c_str());
            ImGui::Unindent();
          }
        }
        else
        {
          bool optionOn = value == "true";
          if (ImGui::Checkbox(option.title.c_str(), &optionOn))
            SetRomOptionOn(config, patch, option, optionOn ? "true" : "false");
        }
        ImGui::Indent();
        if (!option.description.empty())
          ImGui::TextDisabled("%s", option.description.c_str());
        if (!option.requires.empty())
          ImGui::TextDisabled("Needs: %s", Names(option.requires, false).c_str());
        if (!option.conflicts.empty())
          ImGui::TextDisabled("Not with: %s", Names(option.conflicts, false).c_str());
        ImGui::Unindent();
        ImGui::PopID();
      }
      ImGui::EndDisabled();
      ImGui::Unindent();
      ImGui::PopID();
    }
    ImGui::TextDisabled("The game's ROM files are patched as they load, from its next start (Patch_<patch> = true, its options "
                        "Patch_<patch>_<option>, in its section). Patches: %s", RomPatchFolder(s_game.name).c_str());
    if (ImGui::Button("Write the patched ROM files"))
      s_dumpRequested = true;
    ImGui::SameLine();
    ImGui::TextDisabled("the files the patches turned on change, to %s (to program a real board's EPROMs)",
                        PatchedRomFolder(s_game.name).c_str());
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
  }

  // The regions whose file is one of several (Games.xml's choice="title": ECA's drive board program), saved at once in
  // the game's section (ROM_<region> = the file's name), loaded from the game's next start
  static void DrawRomChoices(Util::Config::Node &config)
  {
    if (s_game.rom_choices.empty())
      return;
    ImGui::SeparatorText("ROM files");
    ImGui::PushTextWrapPos(0.0f);
    for (const Game::RomChoice &choice : s_game.rom_choices)
    {
      ImGui::PushID(choice.region.c_str());
      std::string key = Game::ROMChoiceKey(choice.region);
      std::string value = Util::ToLower(Setting(config, key));
      auto current = std::find_if(choice.files.begin(), choice.files.end(), [&](const auto &file) { return file.first == value; });
      if (current == choice.files.end())
        current = choice.files.begin();
      std::string label = choice.region == "driveboard_program" ? "Drive board program" : choice.region;
      ImGui::SetNextItemWidth(ImGui::GetFontSize() * 13);
      if (ImGui::BeginCombo(label.c_str(), current->second.c_str()))
      {
        for (const auto &file : choice.files)
        {
          if (ImGui::Selectable(file.second.c_str(), &file == &*current))
            SetRomPatchSetting(config, key, file.first);
          ImGui::SetItemTooltip("%s", file.first.c_str());
        }
        ImGui::EndCombo();
      }
      ImGui::Indent();
      ImGui::TextDisabled("%s, from the game's next start (%s = %s, in its section). Looked for in its ROM set, the files "
                          "beside it, and the folder's other ROM sets; the first found when the chosen one is missing.",
                          current->first.c_str(), key.c_str(), current->first.c_str());
      ImGui::Unindent();
      ImGui::PopID();
    }
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
  }

  // Emergency Call Ambulance's force feedback: its torque is mostly the front tyres' aligning moment, which with a large
  // steering angle flips every third of a second (grip, slide), knocks with the wheel held; a centring spring under it
  // (WheelBoard.cpp), saved at once in ECA's section when the slider is let go
  static void DrawEcaSpring(Util::Config::Node &config)
  {
    if (s_game.name != "eca" && s_game.parent != "eca")
      return;
    ImGui::SeparatorText("Force feedback");
    int value = std::clamp(config["EcaSpring"].ValueAsDefault<int>(30), 0, 100);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 13);
    if (ImGui::SliderInt("Centring spring", &value, 0, 100, "%d %%"))
    {
      config.Set("EcaSpring", unsigned(value));
      s_changes |= ChangeForceFeedback;
    }
    if (ImGui::IsItemDeactivatedAfterEdit())
      s_patchChanges.emplace_back("EcaSpring", std::to_string(value));
    ImGui::Indent();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("Played under the game's torque during the race: with a large steering angle the front tyres grip "
                        "and slide in turn, and the torque knocks with the wheel held (0: the drive board's alone, 9 %%). "
                        "Applies when the menu closes; saved at once in the [ %s ] section (EcaSpring).", s_game.name.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Unindent();
    ImGui::Spacing();
  }

  static void DrawGamePage(Util::Config::Node &config)
  {
    if (ImGui::BeginTable("Description", 2, ImGuiTableFlags_SizingFixedFit))
    {
      ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_WidthStretch);
      for (const auto &[label, value] : s_info)
      {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", label.c_str());
        ImGui::TableNextColumn();
        ImGui::PushTextWrapPos(0.0f);   // long values (the ROM patches') wrapped
        ImGui::TextUnformatted(value.c_str());
        ImGui::PopTextWrapPos();
      }
      ImGui::EndTable();
    }
    ImGui::Spacing();

    // The game patches the emulator offers for this ROM set: each a setting of its own section, saved at once. No
    // emulator (the front-end's Game Options window): the ROM set's, as its section sets them
    std::vector<IEmulator::GamePatch> patches;
    if (s_emulator)
      patches = s_emulator->GetGamePatches();
    else
    {
      patches = GamePatchesFor(s_game.name);
      for (IEmulator::GamePatch &patch : patches)
        patch.enabled = config[patch.key].ValueAsDefault<bool>(false);
    }
    if (!patches.empty())
    {
      ImGui::SeparatorText("Game patches");
      for (IEmulator::GamePatch &patch : patches)
      {
        ImGui::PushID(patch.key.c_str());
        if (ImGui::Checkbox(patch.label.c_str(), &patch.enabled) && (s_emulator == nullptr || s_emulator->SetGamePatch(patch.key, patch.enabled)))
        {
          config.Set(patch.key, patch.enabled);
          s_patchChanges.emplace_back(patch.key, patch.enabled ? "true" : "false");
        }
        ImGui::Indent();
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", patch.description.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Unindent();
        ImGui::PopID();
      }
      ImGui::TextDisabled("Saved at once in the [ %s ] section of the settings file (%s = true or false).", s_game.name.c_str(),
                          patches.front().key.c_str());
      ImGui::Spacing();
    }

    DrawEcaSpring(config);
    DrawRomChoices(config);
    DrawRomPatches(config);
    if (s_notes.empty())
    {
      ImGui::TextDisabled("No notes for this game in %s", s_notesFile.c_str());
      return;
    }

    // The notes, in at most half the screen's height: scrolled with Page Up and Page Down, or the mouse wheel
    ImGui::SetNextWindowSizeConstraints(ImVec2(0.0f, 0.0f), ImVec2(FLT_MAX, ImGui::GetIO().DisplaySize.y * 0.5f));
    bool scrolls = false;
    if (ImGui::BeginChild("Notes", ImVec2(-FLT_MIN, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY))
    {
      float page = ImGui::GetWindowHeight() * 0.8f;
      if (ImGui::IsKeyPressed(ImGuiKey_PageDown))
        ImGui::SetScrollY(ImGui::GetScrollY() + page);
      if (ImGui::IsKeyPressed(ImGuiKey_PageUp))
        ImGui::SetScrollY(ImGui::GetScrollY() - page);
      for (size_t i = 0; i < s_notes.size(); i++)
      {
        const Note &note = s_notes[i];
        bool afterHeading = i == 0 || s_notes[i - 1].kind == Note::Kind::Heading;
        switch (note.kind)
        {
        case Note::Kind::Heading:
          if (i > 0)
            ImGui::Spacing();
          ImGui::SeparatorText(note.text.c_str());
          break;
        case Note::Kind::Paragraph:
          if (!afterHeading)
            ImGui::Spacing();
          ImGui::TextWrapped("%s", note.text.c_str());
          break;
        case Note::Kind::Bullet:
          if (!afterHeading && s_notes[i - 1].kind == Note::Kind::Paragraph)
            ImGui::Spacing();
          ImGui::Bullet();
          ImGui::SameLine();
          ImGui::TextWrapped("%s", note.text.c_str());
          break;
        }
      }
      scrolls = ImGui::GetScrollMaxY() > 0.0f;
    }
    ImGui::EndChild();
    if (scrolls)
      ImGui::TextDisabled("Page Up / Page Down: scroll the notes");
  }

  void DrawGameOptions(Util::Config::Node &section, bool appearing)
  {
    if (appearing)
    {
      s_emulator = nullptr;
      s_notes = s_notesFile.empty() ? std::vector<Note>() : ReadNotes(s_notesFile, s_noteNames);
    }
    DrawGamePage(section);
  }

  // --- The Controls page, as linuxloader's (organised as Flycast's): the devices found, each with a page that binds
  // the game's inputs to its own; an input's binding (InputStart1 = KEY_1,JOY1_BUTTON9) holds all the devices'

  // "KEY_1,JOY1_BUTTON9" -> {"KEY_1", "JOY1_BUTTON9"}: the alternatives of a binding
  static std::vector<std::string> SplitBinding(const std::string &mapping)
  {
    std::vector<std::string> tokens;
    std::istringstream list(mapping);
    for (std::string token; std::getline(list, token, ',');)
    {
      token = Trim(token);
      if (!token.empty() && Lower(token) != "none")
        tokens.push_back(token);
    }
    return tokens;
  }

  static std::string JoinBinding(const std::vector<std::string> &tokens)
  {
    std::string mapping;
    for (const std::string &token : tokens)
      mapping += (mapping.empty() ? "" : ",") + token;
    return mapping.empty() ? "NONE" : mapping;
  }

  // Whether an alternative of a binding is the device's: its first input is one of the device's (JOY_..., any
  // joystick, is every joystick's)
  static bool Owns(const Device &device, const std::string &token)
  {
    size_t start = token.compare(0, 1, "!") == 0 ? 1 : 0;
    size_t plus = token.find('+');
    std::string first = Lower(token.substr(start, plus == std::string::npos ? std::string::npos : plus - start));
    switch (device.kind)
    {
    case Device::Kind::Keyboard:
      return first.compare(0, 3, "key") == 0;
    case Device::Kind::Mouse:
      return first.compare(0, 5, "mouse") == 0;
    default:
    {
      std::string prefix = "joy" + std::to_string(device.index + 1) + "_";
      return first.compare(0, 4, "joy_") == 0 || first.compare(0, prefix.size(), prefix) == 0;
    }
    }
  }

  static std::vector<std::string> DeviceTokens(const Device &device, const std::string &mapping, bool owned)
  {
    std::vector<std::string> tokens;
    for (const std::string &token : SplitBinding(mapping))
    {
      if (Owns(device, token) == owned)
        tokens.push_back(token);
    }
    return tokens;
  }

  // The prefix of the device's inputs in the bindings
  static std::string DevicePrefix(const Device &device)
  {
    switch (device.kind)
    {
    case Device::Kind::Keyboard: return "KEY_";
    case Device::Kind::Mouse:    return "MOUSE_";
    default:                     return "JOY" + std::to_string(device.index + 1) + "_";
    }
  }

  // An input as the page shows it: "Left", "X axis +", "Button 3", "POV 1 up"... (the binding's own words, tidied)
  static std::string DescribePart(std::string part)
  {
    bool negated = !part.empty() && part[0] == '!';
    if (negated)
      part.erase(0, 1);
    size_t underscore = part.find('_');
    std::string name = underscore == std::string::npos ? part : part.substr(underscore + 1);
    for (char &c : name)
      c = char(std::toupper((unsigned char)c));

    auto takeEnd = [&name](const char *end)
    {
      size_t n = std::strlen(end);
      if (name.size() <= n || name.compare(name.size() - n, n, end) != 0)
        return false;
      name.erase(name.size() - n);
      return true;
    };
    std::string suffix;
    if (takeEnd("_INV"))
      suffix = " (inverted)";
    if (takeEnd("_POS"))
      suffix = " +" + suffix;
    else if (takeEnd("_NEG"))
      suffix = " -" + suffix;

    auto words = [](std::string s)
    {
      for (char &c : s)
        c = c == '_' ? ' ' : char(std::tolower((unsigned char)c));
      if (!s.empty())
        s[0] = char(std::toupper((unsigned char)s[0]));
      return s;
    };
    std::string text;
    if (name.size() > 4 && name.compare(name.size() - 4, 4, "AXIS") == 0)
      text = name.substr(0, name.size() - 4) + " axis";
    else if (name.compare(0, 6, "BUTTON") == 0 && name.size() > 6)
      text = "Button " + name.substr(6);
    else if (name.compare(0, 6, "SLIDER") == 0 && name.size() > 6)
      text = "Slider " + name.substr(6);
    else if (name.compare(0, 3, "POV") == 0 && name.find('_') != std::string::npos)
      text = "POV " + name.substr(3, name.find('_') - 3) + " " + Lower(name.substr(name.find('_') + 1));
    else
      text = words(name);
    return (negated ? "not " : "") + text + suffix;
  }

  static std::string Describe(const std::string &token)
  {
    std::string text;
    std::istringstream parts(token);
    for (std::string part; std::getline(parts, part, '+');)
      text += (text.empty() ? "" : " + ") + DescribePart(Trim(part));
    return text;
  }

  static std::vector<Device> Devices(CInputSystem &system)
  {
    std::vector<Device> devices;
    if (system.GetNumKeyboards() != 0)
      devices.push_back({ Device::Kind::Keyboard, 0, "Keyboard" });
    if (system.GetNumMice() != 0)
      devices.push_back({ Device::Kind::Mouse, 0, "Mouse" });
    for (int i = 0; i < system.GetNumJoysticks(); i++)
    {
      const JoyDetails *details = system.GetJoyDetails(i);
      devices.push_back({ Device::Kind::Joystick, i, details && details->name[0] ? details->name : "Joystick " + std::to_string(i + 1) });
    }
    return devices;
  }

  // A title bar across the page, as Flycast's
  static void Header(const char *label)
  {
    const ImGuiStyle &style = ImGui::GetStyle();
    ImGui::Spacing();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = ImGui::GetFrameHeight();
    ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(ImGuiCol_Header), style.FrameRounding);
    ImGui::SetCursorScreenPos(ImVec2(pos.x + style.FramePadding.x, pos.y + style.FramePadding.y));
    ImGui::TextUnformatted(label);
    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + height + style.ItemSpacing.y));
    ImGui::Dummy(ImVec2(0.0f, 0.0f));
  }

  // sm2-emu's centre bar (as linuxloader's): an axis around its middle, -1 to 1
  static void CentreBar(const char *id, float value)
  {
    const ImGuiStyle &style = ImGui::GetStyle();
    const float width = ImGui::GetContentRegionAvail().x;
    const float height = ImGui::GetFrameHeight() * 0.6f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(id, ImVec2(std::max(width, 1.0f), height));
    ImDrawList *draw = ImGui::GetWindowDrawList();
    const float mid = pos.x + width * 0.5f;
    draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg), style.FrameRounding);
    draw->AddLine(ImVec2(mid, pos.y), ImVec2(mid, pos.y + height), ImGui::GetColorU32(ImGuiCol_TextDisabled));
    const float x = std::round(mid + width * 0.5f * std::clamp(value, -1.0f, 1.0f));
    draw->AddRectFilled(ImVec2(x - 2.0f, pos.y), ImVec2(x + 2.0f, pos.y + height), ImGui::GetColorU32(ImGuiCol_SliderGrabActive));
  }

  // A dot lit while the input is pressed
  static void PressDot(bool on)
  {
    const float size = ImGui::GetFontSize() * 0.7f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(size, ImGui::GetFontSize()));
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(pos.x + size * 0.5f, pos.y + ImGui::GetFontSize() * 0.5f), size * 0.5f,
                                                ImGui::GetColorU32(on ? ImGuiCol_SliderGrabActive : ImGuiCol_FrameBg));
  }

  // The input's value now, from all its devices
  static void DrawValue(CInput &input)
  {
    if (auto *axis = dynamic_cast<CAxisInput *>(&input))
    {
      float off = axis->GetOffValue();
      float span = input.value >= off ? float(axis->GetMaxValue()) - off : off - float(axis->GetMinValue());
      CentreBar("##value", span > 0.0f ? (float(input.value) - off) / span : 0.0f);
    }
    else if (auto *analog = dynamic_cast<CAnalogInput *>(&input))
    {
      float span = float(analog->GetMaxValue()) - float(analog->GetMinValue());
      float fraction = span != 0.0f ? (float(input.value) - analog->GetMinValue()) / span : 0.0f;
      ImGui::ProgressBar(std::clamp(fraction, 0.0f, 1.0f), ImVec2(-FLT_MIN, ImGui::GetFrameHeight() * 0.6f), "");
    }
    else if (auto *button = dynamic_cast<CSwitchInput *>(&input))
      PressDot(input.value != button->GetOffValue());
    else if (dynamic_cast<CGearShift4Input *>(&input))
      ImGui::Text("Gear %u", unsigned(input.value));
    else
      PressDot(input.value != 0);
  }

  static void SetBinding(Util::Config::Node &config, CInput &input, const std::string &mapping)
  {
    input.SetMapping(mapping.c_str());
    std::string key = std::string("Input") + input.id;
    config.Set(key, std::string(input.GetMapping()));
    if (std::find(s_changedBindings.begin(), s_changedBindings.end(), key) == s_changedBindings.end())
      s_changedBindings.push_back(key);
    s_status = "Bindings changed: Save keeps them";
  }

  static void StartCapture(const std::shared_ptr<CInput> &input, bool add = false)
  {
    s_captureAdd = add;
    unsigned flags = s_device.kind == Device::Kind::Keyboard ? READ_KEYBOARD :
                     s_device.kind == Device::Kind::Mouse ? READ_MOUSE : READ_JOYSTICK;
    s_inputs->GetInputSystem()->BeginMappingRead(flags, s_device.index, (input->flags & INPUT_FLAGS_AXIS) != 0);
    s_capturing = true;
    s_captureInput = input;
  }

  // Each frame, the inputs polled: the input read replaces the device's ones in the binding; the other devices' stay
  static void ContinueCapture(Util::Config::Node &config)
  {
    std::string mapping;
    if (!s_capturing || !s_inputs || !s_inputs->GetInputSystem()->ContinueMappingRead(&mapping))
      return;
    std::vector<std::string> tokens = s_captureAdd ? SplitBinding(s_captureInput->GetMapping())
                                                   : DeviceTokens(s_device, s_captureInput->GetMapping(), false);
    if (std::find(tokens.begin(), tokens.end(), mapping) == tokens.end())
      tokens.push_back(mapping);
    SetBinding(config, *s_captureInput, JoinBinding(tokens));
    EndCapture();
  }

  // An input's default binding to the device (Supermodel's defaults, built once)
  static std::vector<std::string> DefaultTokens(const CInput &input)
  {
    static const Util::Config::Node defaults = DefaultConfig();
    const Util::Config::Node *node = defaults.TryGet(std::string("Input") + input.id);
    return DeviceTokens(s_device, node ? node->ValueAs<std::string>() : "NONE", true);
  }

  // An input's binding to the device back to the default, the other devices' kept
  static void ResetInput(Util::Config::Node &config, CInput &input)
  {
    std::vector<std::string> tokens = DeviceTokens(s_device, input.GetMapping(), false);
    for (const std::string &token : DefaultTokens(input))
      tokens.push_back(token);
    std::string mapping = JoinBinding(tokens);
    if (mapping != input.GetMapping())
      SetBinding(config, input, mapping);
  }

  // The device's bindings back to Supermodel's defaults, for the game's inputs
  static void ResetDevice(Util::Config::Node &config)
  {
    for (const std::shared_ptr<CInput> &input : s_inputs->GetGameInputs(s_game))
      ResetInput(config, *input);
  }

  // The game's inputs and their bindings to the device, under a title bar per group of controls
  static void DrawBindings(Util::Config::Node &config)
  {
    std::string group;
    bool tableOpen = false;
    for (const std::shared_ptr<CInput> &input : s_inputs->GetGameInputs(s_game))
    {
      if (!tableOpen || group != input->GetInputGroup())
      {
        if (tableOpen)
          ImGui::EndTable();
        group = input->GetInputGroup();
        Header(group.c_str());
        tableOpen = ImGui::BeginTable(group.c_str(), 4, ImGuiTableFlags_SizingStretchProp);
        if (tableOpen)
        {
          ImGui::TableSetupColumn("##input", ImGuiTableColumnFlags_WidthStretch, 0.34f);
          ImGui::TableSetupColumn("##binding", ImGuiTableColumnFlags_WidthStretch, 0.30f);
          ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch, 0.22f);
          ImGui::TableSetupColumn("##buttons", ImGuiTableColumnFlags_WidthFixed,
                                  ImGui::CalcTextSize("MapAddUnmapDefault").x + ImGui::GetStyle().FramePadding.x * 8.0f +
                                  ImGui::GetStyle().ItemSpacing.x * 3.0f);
        }
      }
      if (!tableOpen)
        continue;

      ImGui::PushID(input->id);
      ImGui::TableNextRow();
      ImGui::TableSetColumnIndex(0);
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(input->label);
      ImGui::SetItemTooltip("Input%s", input->id);

      const std::vector<std::string> tokens = DeviceTokens(s_device, input->GetMapping(), true);
      ImGui::TableSetColumnIndex(1);
      ImGui::AlignTextToFramePadding();
      std::string text;
      for (const std::string &token : tokens)
        text += (text.empty() ? "" : ", ") + Describe(token);
      if (text.empty())
        ImGui::TextDisabled("-");
      else
      {
        ImGui::TextUnformatted(text.c_str());
        ImGui::SetItemTooltip("%s", JoinBinding(tokens).c_str());
      }

      ImGui::TableSetColumnIndex(2);
      DrawValue(*input);

      // A whole axis (Full Steering) comes from an axis: the keyboard has its own inputs for it (Steer Left...)
      ImGui::TableSetColumnIndex(3);
      bool axisOnKeyboard = (input->flags & INPUT_FLAGS_AXIS) && s_device.kind == Device::Kind::Keyboard;
      ImGui::BeginDisabled(axisOnKeyboard);
      if (ImGui::Button("Map"))
        StartCapture(input);
      ImGui::SetItemTooltip(axisOnKeyboard ? "A whole axis: the keyboard has an input for each direction"
                                           : "The input pressed replaces the device's ones");
      ImGui::SameLine();
      if (ImGui::Button("Add"))
        StartCapture(input, true);
      ImGui::SetItemTooltip("The input pressed is added: either one works");
      ImGui::EndDisabled();
      ImGui::SameLine();
      ImGui::BeginDisabled(tokens.empty());
      if (ImGui::Button("Unmap"))
        SetBinding(config, *input, JoinBinding(DeviceTokens(s_device, input->GetMapping(), false)));
      ImGui::EndDisabled();
      ImGui::SameLine();
      const std::vector<std::string> defaults = DefaultTokens(*input);
      ImGui::BeginDisabled(defaults == tokens);
      if (ImGui::Button("Default"))
        ResetInput(config, *input);
      ImGui::EndDisabled();
      std::string defaultText;
      for (const std::string &token : defaults)
        defaultText += (defaultText.empty() ? "" : ", ") + Describe(token);
      ImGui::SetItemTooltip("Default: %s", defaultText.empty() ? "none" : defaultText.c_str());
      ImGui::PopID();
    }
    if (tableOpen)
      ImGui::EndTable();
  }

  // A device's page, over the whole window: its inputs for each of the game's
  static void DrawMappingPage(Util::Config::Node &config)
  {
    if (s_mappingRequest)
    {
      ImGui::OpenPopup("###mapping");
      s_mappingRequest = false;
    }
    const ImGuiViewport *viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowBgAlpha(1.0f);  // a page of its own: nothing shows through
    std::string title = "Bindings: " + s_device.name + "###mapping";
    s_mappingOpen = ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    if (!s_mappingOpen)
      return;

    if (ImGui::Button("Close") || s_mappingClose)
    {
      EndCapture();
      ImGui::CloseCurrentPopup();
    }
    s_mappingClose = false;
    ImGui::SameLine();
    ImGui::TextDisabled("Save or Save for this game, in the settings, keeps the bindings.");

    const char *resetLabel = "Reset...";
    const ImGuiStyle &style = ImGui::GetStyle();
    ImGui::SameLine(ImGui::GetContentRegionMax().x - ImGui::CalcTextSize(resetLabel).x - style.FramePadding.x * 2.0f);
    if (ImGui::Button(resetLabel))
      ImGui::OpenPopup("##reset");
    if (ImGui::BeginPopupModal("##reset", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar))
    {
      ImGui::TextUnformatted("Set this device's bindings back to Supermodel's defaults?");
      if (ImGui::Button("Yes"))
      {
        ResetDevice(config);
        ImGui::CloseCurrentPopup();
      }
      ImGui::SameLine();
      if (ImGui::Button("No"))
        ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }

    if (ImGui::BeginChild("##bindings", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders))
      DrawBindings(config);
    ImGui::EndChild();

    if (s_capturing)
      ImGui::OpenPopup("##capture");
    if (ImGui::BeginPopupModal("##capture", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar))
    {
      if (!s_capturing)
        ImGui::CloseCurrentPopup();
      else
      {
        ImGui::Text("Press an input of %s for: %s", s_device.name.c_str(), s_captureInput->label);
        if (s_captureInput->flags & INPUT_FLAGS_AXIS)
          ImGui::TextDisabled("A whole axis: move it to one end and back");
        ImGui::TextDisabled("Escape: cancel");
        // A click would be the mouse's input: the mouse cancels with Escape only
        if (s_device.kind != Device::Kind::Mouse && ImGui::Button("Cancel"))
          EndCapture();
      }
      ImGui::EndPopup();
    }
    ImGui::EndPopup();
  }

  namespace
  {
    // The limits per effect of the input systems, in % (read at each effect sent)
    struct Limit
    {
      const char *key, *label;
    };
    const Limit kDirectInputLimits[] = { { "DirectInputConstForceLeftMax", "Constant force to the left" },
                                         { "DirectInputConstForceRightMax", "Constant force to the right" },
                                         { "DirectInputSelfCenterMax", "Spring" },
                                         { "DirectInputFrictionMax", "Friction" },
                                         { "DirectInputDamperMax", "Damper" },
                                         { "DirectInputVibrateMax", "Vibration" } };
    const Limit kXInputLimits[] = { { "XInputConstForceMax", "Constant force, as vibration" },
                                    { "XInputConstForceThreshold", "Constant force vibrates from" },
                                    { "XInputVibrateMax", "Vibration" } };
    const Limit kSDLLimits[] = { { "SDLConstForceMax", "Constant force" },
                                 { "SDLSelfCenterMax", "Spring" },
                                 { "SDLFrictionMax", "Friction" },
                                 { "SDLDamperMax", "Damper" },
                                 { "SDLVibrateMax", "Vibration" },
                                 { "SDLConstForceThreshold", "Constant force vibrates from (rumble only)" } };
  }

  static void DrawLimits(Util::Config::Node &config, const Limit *limits, size_t count)
  {
    for (size_t i = 0; i < count; i++)
    {
      if (config.TryGet(limits[i].key) == nullptr)
        continue;
      int value = std::clamp(config[limits[i].key].ValueAsDefault<int>(100), 0, 100);
      ImGui::PushID(limits[i].key);
      if (ImGui::SliderInt(limits[i].label, &value, 0, 100, "%d %%"))
      {
        config.Set(limits[i].key, value);
        s_changes |= ChangeForceFeedback;
      }
      ImGui::SetItemTooltip("%s", limits[i].key);
      ImGui::PopID();
    }
  }

  // linuxloader's force feedback section, with the device that plays the effects and what the game asks now
  static void DrawForceFeedback(Util::Config::Node &config, CInputSystem &system)
  {
    Header("Force feedback");
    bool enabled = config["ForceFeedback"].ValueAsDefault<bool>(false);
    if (ImGui::Checkbox("Force feedback", &enabled))
      config.Set("ForceFeedback", enabled);
    ImGui::SameLine();
    bool simulate = config["SimulateDriveBoard"].ValueAsDefault<bool>(false);
    if (ImGui::Checkbox("Simulate the drive board", &simulate))
      config.Set("SimulateDriveBoard", simulate);
    Wrapped("Force feedback: the game's drive board connected and its effects played. Simulated: the board's logic "
            "instead of its program run. Both from the next start.");

    // The device that plays the effects: by name, whatever its number at the next start
    std::string device = Trim(config["ForceFeedbackDevice"].ValueAsDefault<std::string>(""));
    if (Lower(device) == "auto")
      device.clear();
    const char *automatic = "Automatic";
    std::string preview = device.empty() ? automatic : device + (system.FindJoystick(device) < 0 ? " (not connected)" : "");
    bool any = false;
    if (ImGui::BeginCombo("Device", preview.c_str()))
    {
      auto choose = [&config](const std::string &name)
      {
        config.Set("ForceFeedbackDevice", name);
        s_changes |= ChangeForceFeedback;
      };
      if (ImGui::Selectable(automatic, device.empty()))
        choose(std::string());
      for (int joyNum = 0; joyNum < system.GetNumJoysticks(); joyNum++)
      {
        const JoyDetails *details = system.GetJoyDetails(joyNum);
        if (details == nullptr || !details->hasFFeedback)
          continue;
        std::string label = std::string(details->name) + " (JOY" + std::to_string(joyNum + 1) + ")";
        if (ImGui::Selectable(label.c_str(), !device.empty() && system.FindJoystick(device) == joyNum))
          choose(details->name);
      }
      ImGui::EndCombo();
    }
    for (int joyNum = 0; joyNum < system.GetNumJoysticks(); joyNum++)
    {
      const JoyDetails *details = system.GetJoyDetails(joyNum);
      any |= details != nullptr && details->hasFFeedback;
    }
    if (!any)
      ImGui::TextDisabled("No joystick with force feedback connected.");
    Wrapped("The device that plays the effects, whatever device the steering is read from (a wheel read through vJoy, "
            "another one playing the effects...): on the same axis as the steering's, or its first with force "
            "feedback. Automatic, or the device chosen not connected: the joysticks the steering is bound to.");

    int gain = std::clamp(config["ForceFeedbackGain"].ValueAsDefault<int>(100), 0, 300);
    if (ImGui::SliderInt("Strength", &gain, 0, 300, "%d %%"))
    {
      config.Set("ForceFeedbackGain", gain);
      s_changes |= ChangeForceFeedback;
    }
    bool invert = config["ForceFeedbackInvert"].ValueAsDefault<bool>(false);
    if (ImGui::Checkbox("Invert the direction", &invert))
    {
      config.Set("ForceFeedbackInvert", invert);
      s_changes |= ChangeForceFeedback;
    }
    Wrapped("Strength: of all the effects, in percent of what the game asks; the limits per effect below apply after "
            "it. Invert: if the wheel pulls away from the centre, or turns the wrong way in a collision.");

    // What the game asks now, as it asks it (before the strength and the limits)
    bool shown = false;
    if (s_inputs)
    {
      for (const std::shared_ptr<CInput> &input : s_inputs->GetGameInputs(s_game))
      {
        if (!input->HasForceFeedback())
          continue;
        shown = true;
        ImGui::TextDisabled("Asked by the game now, on %s:", input->label);
        if (ImGui::BeginTable(input->id, 2, ImGuiTableFlags_SizingStretchProp))
        {
          ImGui::TableSetupColumn("##effect", ImGuiTableColumnFlags_WidthStretch, 0.4f);
          ImGui::TableSetupColumn("##force", ImGuiTableColumnFlags_WidthStretch, 0.6f);
          auto row = [](const char *label)
          {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(label);
            ImGui::TableSetColumnIndex(1);
          };
          // A constant force > 0 pushes to the left: drawn to the left
          float constant = input->GetForceFeedback(FFConstantForce);
          row("Constant force");
          CentreBar("##constant", -constant);
          const std::pair<EForceFeedback, const char *> others[] = { { FFSelfCenter, "Spring" }, { FFFriction, "Friction" },
                                                                     { FFDamper, "Damper" }, { FFVibrate, "Vibration" } };
          for (const auto &[effect, label] : others)
          {
            row(label);
            ImGui::ProgressBar(std::clamp(input->GetForceFeedback(effect), 0.0f, 1.0f), ImVec2(-FLT_MIN, ImGui::GetFrameHeight() * 0.6f), "");
          }
          ImGui::EndTable();
        }
      }
    }
    if (!shown)
      ImGui::TextDisabled("The game has sent no force feedback yet.");

    // The limits of the input system in use
    std::string inputSystem = config["InputSystem"].ValueAsDefault<std::string>("");
    std::string title = "Limits per effect (" + inputSystem + ")";
    if (ImGui::TreeNode(title.c_str()))
    {
      if (inputSystem == "sdl" || inputSystem == "sdlgamepad")
        DrawLimits(config, kSDLLimits, IM_ARRAYSIZE(kSDLLimits));
      else
      {
        if (inputSystem == "xinput")
        {
          ImGui::TextDisabled("XInput controllers (vibration motors):");
          DrawLimits(config, kXInputLimits, IM_ARRAYSIZE(kXInputLimits));
          if (config.TryGet("XInputStereoVibration") != nullptr)
          {
            bool both = config["XInputStereoVibration"].ValueAsDefault<bool>(true);
            if (ImGui::Checkbox("Vibrate with both motors", &both))
            {
              config.Set("XInputStereoVibration", both);
              s_changes |= ChangeForceFeedback;
            }
          }
          ImGui::TextDisabled("The other joysticks:");
        }
        DrawLimits(config, kDirectInputLimits, IM_ARRAYSIZE(kDirectInputLimits));
      }
      ImGui::TreePop();
    }
  }

  static void DrawControlsPage(Util::Config::Node &config)
  {
    if (s_inputs == nullptr)
    {
      ImGui::TextDisabled("No inputs to bind.");
      return;
    }
    CInputSystem &system = *s_inputs->GetInputSystem();

    Header("Devices");
    bool joystick = false;
    if (ImGui::BeginTable("##devices", 3, ImGuiTableFlags_SizingStretchProp))
    {
      ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 0.6f);
      ImGui::TableSetupColumn("In the settings", ImGuiTableColumnFlags_WidthStretch, 0.4f);
      ImGui::TableSetupColumn("##map", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("Map").x + ImGui::GetStyle().FramePadding.x * 2.0f);
      ImGui::TableHeadersRow();
      int i = 0;
      for (const Device &device : Devices(system))
      {
        const JoyDetails *details = device.kind == Device::Kind::Joystick ? system.GetJoyDetails(device.index) : nullptr;
        joystick |= details != nullptr;
        ImGui::PushID(i++);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::AlignTextToFramePadding();
        ImGui::Text("%s%s", device.name.c_str(), details && details->hasFFeedback ? " (force feedback)" : "");
        ImGui::TableSetColumnIndex(1);
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s...", DevicePrefix(device).c_str());
        ImGui::TableSetColumnIndex(2);
        if (ImGui::Button("Map"))
        {
          s_device = device;
          s_mappingRequest = true;
        }
        ImGui::PopID();
      }
      ImGui::EndTable();
    }
    if (!joystick)
      ImGui::TextDisabled("No joystick connected.");
    Wrapped("Map: the game's inputs, each bound to the device's own; what other devices are bound to stays.");

    // As hikaruloader's: each of the game's controls, its value now as the game reads it
    Header("What the game receives");
    if (ImGui::BeginTable("##received", 3, ImGuiTableFlags_SizingStretchProp))
    {
      ImGui::TableSetupColumn("##input", ImGuiTableColumnFlags_WidthStretch, 0.45f);
      ImGui::TableSetupColumn("##text", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("Gear 0").x);
      ImGui::TableSetupColumn("##value", ImGuiTableColumnFlags_WidthStretch, 0.45f);
      for (const std::shared_ptr<CInput> &input : s_inputs->GetGameInputs(s_game))
      {
        ImGui::PushID(input->id);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::TextUnformatted(input->label);
        ImGui::TableSetColumnIndex(1);
        if (auto *button = dynamic_cast<CSwitchInput *>(input.get()))
          ImGui::TextUnformatted(input->value != button->GetOffValue() ? "ON" : "OFF");
        else if (dynamic_cast<CGearShift4Input *>(input.get()))
          ImGui::Text("%u", unsigned(input->value));
        else if (dynamic_cast<CAxisInput *>(input.get()) || dynamic_cast<CAnalogInput *>(input.get()))
          ImGui::Text("%02XH", unsigned(input->value) & 0xFFFF);
        else
          ImGui::Text("%u", unsigned(input->value));
        ImGui::TableSetColumnIndex(2);
        if (dynamic_cast<CGearShift4Input *>(input.get()) == nullptr)
          DrawValue(*input);
        ImGui::PopID();
      }
      ImGui::EndTable();
    }
    Wrapped("The values the game reads now, from all the devices (as its input test shows them: 80H a centred wheel).");

    Header("Options");
    bool background = config["BackgroundInput"].ValueAsDefault<bool>(false);
    if (ImGui::Checkbox("Read the controllers in the background", &background))
    {
      config.Set("BackgroundInput", background);
      s_changes |= ChangeInputSystem;
    }
    Wrapped("While another window has the focus, the joysticks are still read and their force feedback played "
            "(input systems dinput, xinput and rawinput; with sdl and sdlgamepad they always are).");
    bool backgroundKeyboard = config["BackgroundKeyboard"].ValueAsDefault<bool>(false);
    if (ImGui::Checkbox("Read the keyboard in the background", &backgroundKeyboard))
    {
      config.Set("BackgroundKeyboard", backgroundKeyboard);
      s_changes |= ChangeInputSystem;
    }
    Wrapped("While another window has the focus, the keys are still read, Escape included (input systems dinput and "
            "rawinput; a cabinet whose front-end keeps the focus). They are read whatever window they are typed in.");
    ImGui::TextDisabled("Input system: %s (changed in the launcher, from the next start)", config["InputSystem"].ValueAsDefault<std::string>("").c_str());

    DrawMappingPage(config);
  }

  // A setting read at start-up only: the standard line under it (as hikaruloader's restartNote)
  static void NextStart()
  {
    ImGui::TextDisabled("Takes effect at the next start.");
  }

  static bool SettingCheck(Util::Config::Node &config, const char *key, const char *label, bool fallback, unsigned change = 0)
  {
    bool value = config[key].ValueAsDefault<bool>(fallback);
    if (!ImGui::Checkbox(label, &value))
      return false;
    config.Set(key, value);
    s_changes |= change;
    return true;
  }

  static bool SettingSlider(Util::Config::Node &config, const char *key, const char *label, int fallback, int min, int max,
                     const char *format, unsigned change = 0)
  {
    int value = std::clamp(config[key].ValueAsDefault<int>(fallback), min, max);
    if (!ImGui::SliderInt(label, &value, min, max, format))
      return false;
    config.Set(key, value);
    s_changes |= change;
    return true;
  }

  // The force feedback (linuxloader's section) and the drive board's own settings, as on a cabinet
  // What each drive board program does with its DIP switches (BackForceFeeder's docs of the programs), by its CRC32
  static const char *DIPSwitchNotes(uint32_t crc)
  {
    switch (crc)
    {
    case 0xC9FAC464: // EPR-19338A
    case 0xDBF88DE6: // EPR-19338
      return "Scud Race's board. 1-3..5: the strength row (the servo board's spring and damping; EPR-19338: 1-3..6, 16 "
             "rows). 1-6: the cabinet, ON deluxe (B0), OFF twin (B1), unless the game sends one. 1-2 ON: the game's "
             "motor power (7x) ignored. 1-7 and 1-8 both ON: the self-test; one alone: a demo (no game). Bank 2: what "
             "the displays show, and the self-test's tests.";
    case 0xB139481D: // EPR-20985
      return "Daytona USA 2's board. 1-3..5: not read. 1-6: the cabinet's tables, ON B0, OFF B1, unless the game sends "
             "one. 1-2 ON: the game's motor power (7x) ignored. 1-7 and 1-8 both ON: the self-test; one alone: a demo "
             "(no game). Bank 2: the displays.";
    case 0xCF64350D: // EPR-20512
      return "Sega Rally 2's board. 1-3..5: the strength row, the servo board's own centring spring and damping (FC 0C "
             "to 44, FD 11 to 51), read only when the game sends B0 or B1: Sega Rally 2 does, ECA does not (row 0, the "
             "weakest spring). 1-6: the cabinet, unused. 1-7 and 1-8 both ON: the self-test; 1-7 alone a torque demo, "
             "1-8 alone random torques (no game). 2-1..2-6: what the displays show.";
    case 0x0C7FAC58: // EPR-18261
      return "Indy 500's board (Le Mans 24's TWIN-NORMAL). Switch n is bit 8 - n (measured). 1-1..1-3: added to every "
             "power (0 to 7). 1-7, 1-8: both OFF the game. 2-1 ON: the springs also brake.";
    case 0x65082B14: // EPR-21119
      return "Star Wars Trilogy's board. 1-7 and 1-8 both ON: the self-test (read at reset only).";
    case 0x546C5D1A: // EPR-16488A
    case 0x9A33B437: // EPR-17891
      return "Daytona USA's and Sega Rally's board. 1..3: added to every power. 4 ON: no calibration at power-up "
             "(OFF: the wheel must move by itself then, up to 85 s, or there is no force). 5 ON (Sega Rally): the "
             "display shows the last byte received.";
    case 0x45C02763: // EPR-15111
      return "Virtua Racing's board: a bank per player. 1..3: the motor's weight. 4 ON: no calibration (and mandatory "
             "for a missing seat).";
    default:
      return "Switch n taken as bit n - 1 of the byte the program reads, ON reading 0.";
    }
  }

  // The drive board's two banks of DIP switches as the game's settings set them (DriveBoardDIP1/2: switches 1 to 8,
  // '1' ON), else as the board has them now
  static void DrawDIPSwitches(Util::Config::Node &config)
  {
    CDriveBoard *board = s_emulator ? s_emulator->GetDriveBoard() : nullptr;
    if (board == nullptr || board->GetType() == Game::DRIVE_BOARD_SKI || board->GetType() == Game::DRIVE_BOARD_NONE)
      return;
    Header("DIP switches");
    UINT8 live[2];
    board->GetDIPSwitches(live[0], live[1]);
    bool reversed = board->DIPSwitchesReversed();
    bool anySet = false;
    for (int bank = 1; bank <= 2; bank++)
    {
      const char *key = bank == 1 ? "DriveBoardDIP1" : "DriveBoardDIP2";
      std::string text = config[key].ValueAsDefault<std::string>("");
      bool set = text.size() == 8 && text.find_first_not_of("01") == std::string::npos;
      anySet |= set;
      std::string switches(8, '0');
      for (int n = 1; n <= 8; n++)
        switches[n - 1] = set ? text[n - 1] : (((live[bank - 1] >> (reversed ? 8 - n : n - 1)) & 1) == 0 ? '1' : '0');
      ImGui::Text("Bank %d", bank);
      for (int n = 1; n <= 8; n++)
      {
        ImGui::SameLine();
        bool on = switches[n - 1] == '1';
        std::string label = std::to_string(bank) + "-" + std::to_string(n) + "##dip";
        if (ImGui::Checkbox(label.c_str(), &on))
        {
          switches[n - 1] = on ? '1' : '0';
          config.Set(key, switches);
        }
      }
      ImGui::SameLine();
      ImGui::TextDisabled(set ? "(set for this game)" : "(the board's)");
    }
    Wrapped("Ticked: the switch ON. Set here, a bank replaces the board's own switches (with bank 1, the strength "
            "switches of a configuration file's ForceFeedbackStrength).");
    if (anySet && ImGui::Button("Back to the board's switches"))
    {
      config.Set("DriveBoardDIP1", std::string());
      config.Set("DriveBoardDIP2", std::string());
    }
    NextStart();
    char crc[16];
    snprintf(crc, sizeof(crc), "%08X", board->ProgramCRC());
    ImGui::TextDisabled("Program CRC32 %s", crc);
    Wrapped(DIPSwitchNotes(board->ProgramCRC()));
  }

  static void DrawForceFeedbackPage(Util::Config::Node &config)
  {
    if (s_inputs == nullptr)
    {
      ImGui::TextDisabled("No inputs: no force feedback.");
      return;
    }
    DrawForceFeedback(config, *s_inputs->GetInputSystem());

    // Their panels alone have the spring (the games whose board is CModel2DriveBoard)
    const std::string &family = s_game.parent.empty() ? s_game.name : s_game.parent;
    if (family == "daytona" || family == "srallyc" || family == "vr")
    {
      Header("Drive board");
      SettingSlider(config, "PanelSpring", "Panel spring", 20, 0, 100, "%d %%", ChangeForceFeedback);
      Wrapped("The panel's light centring spring, which the game's drive board makes up for. In percent of Sega Rally's "
              "strongest torque.");
    }
    DrawDIPSwitches(config);
    DrawEnhancedForceFeedback(config);
    DrawSrallycEnhanced(config);
    DrawScudEnhanced(config);
    DrawDirtEnhanced(config);
  }

  // Dirt Devils' ENHANCED (Model3/DirtFfb.h): read every frame, so applied at once. Its preset: the values tuned on a
  // wheel (the game's friction down to 10 % letting the bumps and the centring through), ticked while they all hold.
  // Its own settings only: the limits per effect are every game's, and the standard force feedback's
  struct DirtPresetValue
  {
    const char *key;
    int value;
  };
  static constexpr DirtPresetValue kDirtPreset[] = { { "FFBDirtCentring", 80 }, { "FFBDirtSlide", 80 }, { "FFBDirtBumps", 80 },
                                                     { "FFBDirtLanding", 100 }, { "FFBDirtWallHit", 100 }, { "FFBDirtCarHit", 100 },
                                                     { "FFBDirtGameForce", 0 }, { "FFBDirtSpring", 0 }, { "FFBDirtGameRumble", 0 },
                                                     { "FFBDirtGameFriction", 10 } };

  // The preset's values all held
  static bool DirtPresetHolds(Util::Config::Node &config)
  {
    for (const DirtPresetValue &v : kDirtPreset)
      if (config[v.key].ValueAsDefault<int>(-1) != v.value)
        return false;
    return true;
  }

  static void DirtPresetApply(Util::Config::Node &config)
  {
    for (const DirtPresetValue &v : kDirtPreset)
      config.Set(v.key, v.value);
  }

  static void DrawDirtEnhanced(Util::Config::Node &config)
  {
    if (s_game.name != "dirtdvls" && s_game.parent != "dirtdvls")
      return;
    Header("Dirt Devils: ENHANCED");
    SettingCheck(config, "FFBDirt", "ENHANCED force feedback", false);
    ImGui::SameLine();
    ImGui::BeginDisabled(!config["FFBDirt"].ValueAsDefault<bool>(false));
    bool preset = DirtPresetHolds(config);
    if (ImGui::Checkbox("Preset", &preset) && preset)
      DirtPresetApply(config);
    ImGui::EndDisabled();
    Wrapped("The wheel's force worked out from the player's car during a race, the way Gaelco's ATV Track drives its "
            "handlebar: a centring spring and a pull toward the counter-steer in a slide, both weighed by how hard the "
            "front wheels press on the ground (light over a crest, limp in the air, heavy in a compression); kicks "
            "from bumps under one front wheel; a slam on landing; kicks on wall and car hits. The game's own force, "
            "spring and rumble are off (raise them to mix them in), its friction at 10 %. Preset: the tuned values; it "
            "unticks once one is changed, and ticking it brings them back. Off: the drive board's force as the game "
            "sends it.");
    ImGui::BeginDisabled(!config["FFBDirt"].ValueAsDefault<bool>(false));
    SettingSlider(config, "FFBDirtCentring", "Centring (full lock)", 80, 0, 100, "%d %%");
    SettingSlider(config, "FFBDirtSlide", "Slide (counter-steer pull)", 80, 0, 100, "%d %%");
    SettingSlider(config, "FFBDirtBumps", "Bumps (one front wheel)", 80, 0, 100, "%d %%");
    SettingSlider(config, "FFBDirtLanding", "Landings", 100, 0, 200, "%d %%");
    SettingSlider(config, "FFBDirtWallHit", "Wall hits", 100, 0, 200, "%d %%");
    SettingSlider(config, "FFBDirtCarHit", "Car hits", 100, 0, 200, "%d %%");
    SettingSlider(config, "FFBDirtGameForce", "Game force (its torque)", 0, 0, 200, "%d %% of its own");
    SettingSlider(config, "FFBDirtSpring", "Game centring spring", 0, 0, 200, "%d %% of its own");
    SettingSlider(config, "FFBDirtGameRumble", "Game rumble", 0, 0, 100, "%d %% of its own");
    SettingSlider(config, "FFBDirtGameFriction", "Game friction", 10, 0, 100, "%d %% of its own");
    ImGui::EndDisabled();
    Wrapped("Applied at once. Each in percent of the full force; landings and hits can go past it.");
    ImGui::Spacing();
    Wrapped("Preset: the tuned values of these sliders. Changing any of them unticks it; ticking it puts them back.");
    Wrapped("Centring (full lock): the pull back to the middle at full lock, with the front wheels at their usual load "
            "and at speed. Lighter over crests and with the nose up, none in the air, heavier in compressions; a "
            "fifth of it nearly stopped, full from 45 km/h.");
    Wrapped("Slide (counter-steer pull): the pull toward the way the car is going while it slides sideways, growing "
            "with the slide angle; weighed by the front wheels' load like the centring.");
    Wrapped("Bumps (one front wheel): kicks when one front wheel is pressed harder than the other (a rock, a rut, the "
            "edge of a ramp): the wheel is pushed toward that side. The terrain's texture.");
    Wrapped("Landings: a slam as the car lands from a jump, toward the front wheel that touches down first, and a "
            "thud (a short strong vibration); stronger the faster the car falls and the faster it goes.");
    Wrapped("Wall hits: a kick away from the wall, stronger for a hard hit than for a scrape.");
    Wrapped("Car hits: a kick away from the rival touched, stronger with the speed the two cars meet at.");
    Wrapped("Game force, Game centring spring, Game rumble: the drive board's own torque, spring and vibration, as the "
            "game sends them, in percent of their own. Off by default (ENHANCED makes the whole force); raise them to "
            "mix the game's in. All three are cut while the car is in the air.");
    Wrapped("Game friction: the drive board's friction, in percent of its own. More of it hides the bumps and the "
            "centring.");
  }

  // Scud Race's ENHANCED (Model3/ScudFfb.h): read every frame, so applied at once
  static void DrawScudEnhanced(Util::Config::Node &config)
  {
    if (s_game.name != "scud" && s_game.name != "scudau")
      return;
    Header("Scud Race: ENHANCED");
    SettingCheck(config, "FFBScud", "ENHANCED force feedback", false);
    Wrapped("Effects during a race, from the player's car, over the drive board's spring and rumble: a pull the way the car slides "
            "(counter-steer, in place of the game's own slide) and the tyres' judder; thuds on car and "
            "wall hits, a scrape along walls, a shove from a rival alongside; a push at each gear change; a thump on "
            "landing from a jump; grass, the "
            "gutter by the walls and the run-off under the wheels. The game's own torque is off by default (raise Game force "
            "to add it). Off: the drive board's force as the game sends it.");
    ImGui::BeginDisabled(!config["FFBScud"].ValueAsDefault<bool>(false));
    SettingSlider(config, "FFBScudGameForce", "Game force (its torque)", 0, 0, 200, "%d %% of its own");
    SettingSlider(config, "FFBScudSpring", "Game centring spring", 100, 0, 200, "%d %% of its own");
    SettingSlider(config, "FFBScudGameRumble", "Game rumble", 100, 0, 100, "%d %% of its own");
    SettingSlider(config, "FFBScudDrift", "Drift (counter-steer pull)", 100, 0, 100, "%d %%");
    SettingSlider(config, "FFBScudScrub", "Slide judder (tyres)", 50, 0, 100, "%d %%");
    SettingSlider(config, "FFBScudCarHit", "Car hits", 150, 0, 200, "%d %%");
    SettingSlider(config, "FFBScudWallHit", "Wall hits", 110, 0, 200, "%d %%");
    SettingSlider(config, "FFBScudWallScrape", "Wall scrape", 35, 0, 100, "%d %%");
    SettingSlider(config, "FFBScudCarShove", "Car shove (pull)", 40, 0, 100, "%d %%");
    SettingSlider(config, "FFBScudCarRub", "Car rub (rumble)", 30, 0, 100, "%d %%");
    SettingSlider(config, "FFBScudGearShift", "Gear shift", 50, 0, 200, "%d %%");
    SettingSlider(config, "FFBScudLanding", "Landings", 100, 0, 200, "%d %%");
    SettingSlider(config, "FFBScudGrass", "Grass hum", 45, 0, 100, "%d %%");
    SettingSlider(config, "FFBScudGutter", "Gutter rumble (by the walls)", 50, 0, 100, "%d %%");
    SettingSlider(config, "FFBScudRunoff", "Run-off buzz", 40, 0, 100, "%d %%");
    ImGui::EndDisabled();
    Wrapped("Applied at once. Each in percent of the full force; hits and gear shift can go past it.");
  }

  // Sega Rally Championship's ENHANCED (Model2/SrallycFfb.h): read every frame, so applied at once
  static void DrawSrallycEnhanced(Util::Config::Node &config)
  {
    if (s_game.name != "srallyc" && s_game.name != "srallycb" && s_game.name != "srallycdx")   // (CSrallycFfb::Supports)
      return;
    Header("Sega Rally: ENHANCED");
    SettingCheck(config, "FFBSrallyc", "ENHANCED force feedback", false);
    Wrapped("Added to the drive board's own force, from the game's state (as the Sega Rally PC port's FFB extras): "
            "a thud on landing, stronger the faster the fall; thuds on wall and car hits; a scrape grinding along a "
            "wall; a rub and a shove while a rival leans on you (the game's own contact push); stones and a gravel buzz on dirt (faster sliding), a drag in mud, a hum on grass, a judder on tarmac while sliding; a push at each "
            "gear change; a lighter wheel in the air. Off: the drive board's force as the game sends it.");
    ImGui::BeginDisabled(!config["FFBSrallyc"].ValueAsDefault<bool>(false));
    SettingSlider(config, "FFBSrallycGameForce", "Game force (in a race)", 100, 0, 200, "%d %% of its own");
    SettingSlider(config, "FFBSrallycLanding", "Landings", 200, 0, 300, "%d %%");
    SettingSlider(config, "FFBSrallycWallHit", "Wall hits", 140, 0, 200, "%d %%");
    SettingSlider(config, "FFBSrallycWallScrape", "Wall scrape", 30, 0, 100, "%d %%");
    SettingSlider(config, "FFBSrallycCarHit", "Car hits", 160, 0, 200, "%d %%");
    SettingSlider(config, "FFBSrallycCarRub", "Car rub", 12, 0, 100, "%d %%");
    SettingSlider(config, "FFBSrallycCarShove", "Car shove", 40, 0, 100, "%d %%");
    SettingSlider(config, "FFBSrallycGearShift", "Gear shift", 70, 0, 200, "%d %%");
    SettingSlider(config, "FFBSrallycStones", "Stones (dirt)", 55, 0, 100, "%d %%");
    SettingSlider(config, "FFBSrallycGravel", "Gravel buzz (dirt)", 50, 0, 100, "%d %%");
    SettingSlider(config, "FFBSrallycMud", "Mud", 35, 0, 100, "%d %%");
    SettingSlider(config, "FFBSrallycGrass", "Grass hum", 40, 0, 100, "%d %%");
    SettingSlider(config, "FFBSrallycJudder", "Tarmac judder (sliding)", 25, 0, 100, "%d %%");
    SettingSlider(config, "FFBSrallycAir", "In the air", 25, 0, 100, "%d %% of the force");
    ImGui::EndDisabled();
    Wrapped("Applied at once. Each in percent of the full force; landings, hits and gear shift can go past it.");
  }

  // Sega Rally 2's ENHANCED force feedback (Model3/Srally2Ffb.h): read every frame, so applied at once
  static void DrawEnhancedForceFeedback(Util::Config::Node &config)
  {
    if (s_game.name != "srally2")
      return;
    Header("Sega Rally 2: ENHANCED");
    SettingCheck(config, "FFBEnhanced", "ENHANCED force feedback", false);
    Wrapped("During a race, the wheel's force worked out from the car (as the native PC port's FFB MODE ENHANCED): "
            "self-aligning torque, the surfaces and bumps, hits on walls and cars, landings. Off: the drive board's "
            "own force, as the game sends it. Outside the races, the drive board's always.");
    ImGui::BeginDisabled(!config["FFBEnhanced"].ValueAsDefault<bool>(false));
    SettingCheck(config, "FFBEnhancedPlus", "ENHANCED PLUS", false);
    Wrapped("ENHANCED and, from each wheel's suspension and the ground under it: the pull of a side slope, the "
            "steering heavier into a dip and lighter over a crest, and a bump under one front wheel kicking the "
            "wheel to its side, and on a landing, the first wheels down; the tyres juddering in a slide on tarmac. Off: "
            "ENHANCED as it is.");
    ImGui::BeginDisabled(!config["FFBEnhancedPlus"].ValueAsDefault<bool>(false));
    SettingSlider(config, "FFBEnhancedPlusSlope", "PLUS: side slope", 50, 0, 100, "%d %%");
    SettingSlider(config, "FFBEnhancedPlusLoad", "PLUS: load", 50, 0, 100, "%d %%");
    SettingSlider(config, "FFBEnhancedPlusKicks", "PLUS: kicks", 50, 0, 100, "%d %%");
    SettingSlider(config, "FFBEnhancedPlusSlide", "PLUS: tarmac slide judder", 50, 0, 100, "%d %%");
    ImGui::EndDisabled();
    SettingSlider(config, "FFBEnhancedSelfAligning", "Self aligning", 70, 0, 100, "%d %%");
    SettingSlider(config, "FFBEnhancedRoad", "Road feel", 50, 0, 100, "%d %%");
    SettingSlider(config, "FFBEnhancedImpacts", "Impacts", 70, 0, 100, "%d %%");
    SettingSlider(config, "FFBEnhancedDamper", "Damper", 20, 0, 100, "%d %%");
    SettingSlider(config, "FFBEnhancedCentring", "Low speed centring", 25, 0, 100, "%d %%");
    SettingSlider(config, "FFBEnhancedContactDelay", "Car hit timing", 4, 0, 15, "%d frames late");
    ImGui::EndDisabled();
    Wrapped("Applied at once. Damper: the wheel's own damper effect while ENHANCED drives it (none in the air). "
            "Car hit timing: not a detection (car hits come from the game's own collision push, wall hits from its "
            "collision sound), only how many frames a hit by another car waits before it is felt, to line up with "
            "the picture. Counted from the old collision sound, which came a frame after contact: 0 is felt 1 frame "
            "after contact, 4 is 5. Wall hits are never delayed.");
  }

  static void DrawSoundPage(Util::Config::Node &config)
  {
    Header("Volume");
    SettingSlider(config, "SoundVolume", "Sound", 100, 0, 200, "%d %%");
    SettingSlider(config, "MusicVolume", "Music", 100, 0, 200, "%d %%");
    Wrapped("Music: the MPEG music board's (Model 3's Digital Sound Board, Star Wars Arcade's). Both change at once, "
            "as with the volume keys.");
    const bool namco = s_game.platform == Game::PLATFORM_NAMCOSYSTEM21 || s_game.platform == Game::PLATFORM_NAMCOSYSTEM22 ||
                       s_game.platform == Game::PLATFORM_NAMCOSYSTEM23;
    const char *masterKey = s_game.platform == Game::PLATFORM_MODEL1 ? "MasterVolumeModel1" :
                            s_game.platform == Game::PLATFORM_MODEL2 ? "MasterVolumeModel2" :
                            s_game.platform == Game::PLATFORM_SYSTEM32 ? "MasterVolumeSystem32" :
                            namco ? "MasterVolumeNamco" : "MasterVolumeModel3";
    const char *masterLabel = s_game.platform == Game::PLATFORM_MODEL1 ? "Model 1 master" :
                              s_game.platform == Game::PLATFORM_MODEL2 ? "Model 2 master" :
                              s_game.platform == Game::PLATFORM_SYSTEM32 ? "System 32 master" :
                              namco ? "Namco master" : "Model 3 master";
    SettingSlider(config, masterKey, masterLabel, 100, 0, 400, "%d %%");
    Wrapped((std::string("The whole mix of this platform's games, after Sound and Music (") + masterKey +
             ", up to 400 %: a stereo output averages the front and rear channels). Past full scale the sound clips: "
             "raise it by ear.").c_str());
    SettingCheck(config, "FlipStereo", "Swap left and right", false);

    Header("Output");
    static const int kChannels[] = { 1, 2, 4 };
    static const char *const kChannelNames[] = { "Mono", "Stereo", "Quad (4 channels)" };
    int channels = config["NbSoundChannels"].ValueAsDefault<int>(4), choice = 2;
    for (int i = 0; i < 3; i++)
    {
      if (kChannels[i] == channels)
        choice = i;
    }
    if (ImGui::Combo("Channels", &choice, kChannelNames, 3))
      config.Set("NbSoundChannels", kChannels[choice]);
    float lr = config["BalanceLeftRight"].ValueAsDefault<float>(0.0f);
    float fr = config["BalanceFrontRear"].ValueAsDefault<float>(0.0f);
    if (ImGui::SliderFloat("Balance left / right", &lr, -100.0f, 100.0f, "%.0f %%"))
      config.Set("BalanceLeftRight", lr);
    if (ImGui::SliderFloat("Balance front / rear", &fr, -100.0f, 100.0f, "%.0f %%"))
      config.Set("BalanceFrontRear", fr);
    NextStart();

    Header("Emulation");
    SettingCheck(config, "EmulateSound", "Emulate the sound board", true);
    SettingCheck(config, "EmulateDSB", "Emulate the music board (Digital Sound Board)", true);
    NextStart();
  }

  static void DrawEmulationPage(Util::Config::Node &config)
  {
    Header("Model 3");
    int mhz = int(std::min(config["PowerPCFrequency"].ValueAsDefault<unsigned>(0), 200u));
    if (ImGui::SliderInt("PowerPC frequency", &mhz, 0, 200, mhz == 0 ? "Auto" : "%d MHz"))
      config.Set("PowerPCFrequency", unsigned(mhz));
    Wrapped("Auto: the frequency of the game's stepping. Higher is closer to the boards' speed in some games (fewer "
            "slowdowns) and needs a faster PC.");
    SettingCheck(config, "New3DEngine", "New 3D engine", true);
    ImGui::SameLine();
    SettingCheck(config, "QuadRendering", "Quad rendering", true);
    NextStart();

    Header("Model 1 and Model 2");
    SettingCheck(config, "HighLevelGeometrizer", "Simulate the geometrizer", true);
    Wrapped("Off: the video board's DSPs run their own programs (slower; the reference for comparisons).");
    int transparency = std::clamp(config["Transparency"].ValueAsDefault<int>(0), 0, 2);
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8);
    if (ImGui::Combo("Translucent polygons", &transparency, "Original\0Moire\0Blend\0"))
      config.Set("Transparency", transparency);
    Wrapped("Original: every other pixel (a 1x1 checkerboard at any resolution); moire: every other pixel of the native "
            "496x384 grid, scaled; blend: 50 % blended.");
    NextStart();

    Header("Threads");
    SettingCheck(config, "MultiThreaded", "Run the boards in several threads", true);
    SettingCheck(config, "GPUMultiThreaded", "Prepare the 3D in another thread", true);
    NextStart();

    Header("Drive board");
    SettingCheck(config, "SimulateDriveBoard", "Simulate the drive board", false);
    Wrapped("Its program's logic instead of its Z80 running the program. Without the board's ROM, a program that is "
            "simulated always is (Indy 500's EPR-18261, missing from MAME's sets).");
    NextStart();
  }

  static void DrawNetworkSection(Util::Config::Node &config)
  {
    Header("Network (linked cabinets)");
    SettingCheck(config, "Network", "Network board", false);
    ImGui::SameLine();
    SettingCheck(config, "SimulateNet", "Simulated", true);
    SettingCheck(config, "NetAuto", "Automatic link", false);
    Wrapped("Automatic link: the machines started with the game on the local network, within a few seconds, find each "
            "other. The settings below are not used then. Windows only.");
    ImGui::BeginDisabled(!config["Network"].ValueAsDefault<bool>(false) || config["NetAuto"].ValueAsDefault<bool>(false));
    int in = int(config["PortIn"].ValueAsDefault<unsigned>(1970));
    int out = int(config["PortOut"].ValueAsDefault<unsigned>(1971));
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
    if (ImGui::InputInt("Port in", &in, 0))
      config.Set("PortIn", unsigned(std::clamp(in, 1, 65535)));
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
    if (ImGui::InputInt("Port out", &out, 0))
      config.Set("PortOut", unsigned(std::clamp(out, 1, 65535)));
    char address[64];
    snprintf(address, sizeof(address), "%s", config["AddressOut"].ValueAsDefault<std::string>("127.0.0.1").c_str());
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    if (ImGui::InputText("Next cabinet's address", address, sizeof(address)))
      config.Set<std::string>("AddressOut", address);
    ImGui::EndDisabled();
    Wrapped("The network board that links cabinets: each sends to the next one's address and port in, the last to the "
            "first.");
    NextStart();
  }

  static void DrawScoreSection(Util::Config::Node &config)
  {
    Header("Online scores");
    SettingCheck(config, "ScoreSync", "Keep the scores with a server", false);
    ImGui::BeginDisabled(!config["ScoreSync"].ValueAsDefault<bool>(false));
    char server[128], cabinet[64];
    snprintf(server, sizeof(server), "%s", config["ScoreServer"].ValueAsDefault<std::string>("").c_str());
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    if (ImGui::InputText("Server (address:port)", server, sizeof(server)))
      config.Set<std::string>("ScoreServer", server);
    snprintf(cabinet, sizeof(cabinet), "%s", config["ScoreCabinet"].ValueAsDefault<std::string>("").c_str());
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 12.0f);
    if (ImGui::InputText("This machine's name", cabinet, sizeof(cabinet)))
      config.Set<std::string>("ScoreCabinet", cabinet);
    ImGui::EndDisabled();
    Wrapped("Off: nothing is sent, the scores stay in this machine's NVRAM. On: the game's backup RAM (scores and "
            "settings) is sent to the server, and its best scores are put in the game. Windows only.");
    NextStart();
  }

  // A binding as the About page shows it: each alternative with its device, "Alt + R", "Joystick 1: Button 3"
  static std::string DescribeBinding(const std::string &mapping)
  {
    std::string text;
    for (const std::string &token : SplitBinding(mapping))
    {
      std::string trimmed = Trim(token);
      if (trimmed.empty() || trimmed == "NONE")
        continue;
      std::string device;
      std::string first = trimmed.substr(0, trimmed.find('+'));
      size_t joy = first.find("JOY");
      if (first.rfind("MOUSE", 0) == 0 || first.rfind("!MOUSE", 0) == 0)
        device = "Mouse: ";
      else if (joy != std::string::npos && joy <= 1 && first.find('_') != std::string::npos)
      {
        std::string number = first.substr(joy + 3, first.find('_') - joy - 3);
        device = number.empty() ? "Any joystick: " : "Joystick " + number + ": ";
      }
      text += (text.empty() ? "" : ", ") + device + Describe(trimmed);
    }
    return text.empty() ? "(none)" : text;
  }

  // The emulator's own keys (the inputs of the UI group: save states, pause...), as bound now
  static void DrawEmulatorKeys()
  {
    // What some do beyond their names
    static const struct { const char *id; const char *note; } kNotes[] = {
      { "UIMenu",       "this menu (the game paused while it is open)" },
      { "UIExit",       "quits Supermodel" },
      { "UIReset",      "resets the game's board" },
      { "UIPause",      "pauses or resumes the game" },
      { "UISaveState",  "saves the game's state in the current slot" },
      { "UIChangeSlot", "the next slot (0 to 9) for the save states" },
      { "UILoadState",  "loads the current slot's state" },
      { "UIClearNVRAM", "clears the game's NVRAM (its settings and records)" },
      { "UIScreenShot", "a BMP file in the Screenshots folder" },
      { "UISelectCrosshairs", "the light guns' crosshairs (games with light guns)" },
      { "UIToggleFrameLimit", "the game held to its frame rate, or not (as fast as it can)" },
      { "UIDumpInputState", "writes the inputs' states to the log" },
      { "UIDumpTimings", "writes the frame timings to the log" },
    };

    Header("Emulator keys");
    if (s_inputs == nullptr)
    {
      ImGui::TextDisabled("No inputs: the keys show once a game runs.");
      return;
    }
    if (ImGui::BeginTable("EmulatorKeys", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV))
    {
      ImGui::TableSetupColumn("Action");
      ImGui::TableSetupColumn("Keys");
      ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch);
      ImGui::TableHeadersRow();
      for (unsigned i = 0; i < s_inputs->Count(); i++)
      {
        std::shared_ptr<CInput> input = (*s_inputs)[i];
        if (!input || !input->IsUIInput())
          continue;
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(input->label);
        ImGui::TableNextColumn();
        ImGui::TextUnformatted(DescribeBinding(input->GetMapping()).c_str());
        ImGui::TableNextColumn();
        for (const auto &note : kNotes)
        {
          if (std::strcmp(note.id, input->id) == 0)
          {
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextDisabled("%s", note.note);
            ImGui::PopTextWrapPos();
          }
        }
      }
      ImGui::EndTable();
    }
    Wrapped("Changed in the settings file, \"Input\" and the action's name: InputUIPause = KEY_ALT+KEY_P, "
            "InputUISaveState = KEY_F5... (or with -config-inputs). In this menu: Escape closes it, Page Up and Page Down "
            "scroll the game's notes; a gamepad's D-pad, A and B move, choose and go back, LB and RB change the page.");
  }

  static void DrawAboutPage()
  {
    ImGui::Text("Supermodel FFB Edition %s", SupermodelVersion().c_str());
    ImGui::TextUnformatted("A Sega Model 1, 2 and 3 arcade emulator.");
    Wrapped("Copyright 2003-2026 The Supermodel Team. GNU General Public License, version 3 or later.");
    ImGui::Spacing();
    Wrapped("This edition (njz3's fork): force feedback with the drive boards emulated or simulated, outputs, linked "
            "cabinets, agent mode, this menu (as windowsloader's, linuxloader's and hikaruloader's).");
    Header("With");
    ImGui::BulletText("SDL2, SDL2_net (zlib licence)");
    ImGui::BulletText("Dear ImGui, Omar Cornut (MIT)");
    ImGui::BulletText("zlib, Jean-loup Gailly and Mark Adler");
    ImGui::BulletText("Musashi 68000 core, Karl Stenerud");
    ImGui::BulletText("MAME's work on the Model 1 and 2 boards (BSD-3-Clause)");
    DrawEmulatorKeys();
    Header("Files");
    if (!s_logFile.empty())
      ImGui::TextDisabled("Log: %s", s_logFile.c_str());
    if (!s_notesFile.empty())
      ImGui::TextDisabled("Game notes: %s", s_notesFile.c_str());
    ImGui::TextDisabled("The settings file in use is shown under the pages.");
  }

  void Draw(Util::Config::Node &config, const std::string &title, const std::string &settingsFile, bool gameFile)
  {
    if (!s_open)
      return;

    ContinueCapture(config);
    ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;  // the menu's pointer, set by the backend
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    Scale(ImGui::GetIO().DisplaySize.y);
    ImGui::NewFrame();

    // As windowsloader's: a fixed size in the middle of the window, the pages scrolling above the buttons, which stay in
    // view (hikaruloader's footer)
    const ImGuiIO &io = ImGui::GetIO();
    float width = std::min(std::max(ImGui::GetFontSize() * 50.0f, io.DisplaySize.x * 0.72f), io.DisplaySize.x * 0.96f);
    float height = std::min(std::max(ImGui::GetFontSize() * 24.0f, io.DisplaySize.y * 0.8f), io.DisplaySize.y * 0.96f);
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.92f);
    ImGui::Begin("Settings", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextWrapped("%s", title.c_str());

    // The tab asked for (SelectPage), the others as the user clicks them
    Page select = s_page;
    bool selecting = s_selectPage;
    s_selectPage = false;
    const ImGuiStyle &style = ImGui::GetStyle();
    float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetTextLineHeightWithSpacing() + style.ItemSpacing.y * 2.0f;
    if (!s_status.empty())
      footer += ImGui::GetTextLineHeightWithSpacing();
    ImGui::BeginChild("##pages", ImVec2(0.0f, -footer));
    if (ImGui::BeginTabBar("Pages", ImGuiTabBarFlags_FittingPolicyScroll))
    {
      struct Tab
      {
        const char *name;
        Page page;
      };
      static const Tab kTabs[] = { { "Game", Page::Game }, { "Controls", Page::Controls }, { "Display", Page::Display },
                                   { "Sound", Page::Sound }, { "Force feedback", Page::ForceFeedback },
                                   { "Emulation", Page::Emulation }, { "Outputs and network", Page::Outputs },
                                   { "About", Page::About } };
      bool controls = false;
      for (const Tab &tab : kTabs)
      {
        if (!ImGui::BeginTabItem(tab.name, nullptr, selecting && select == tab.page ? ImGuiTabItemFlags_SetSelected : 0))
          continue;
        s_page = tab.page;
        ImGui::BeginChild("##page");
        switch (tab.page)
        {
        case Page::Game:          DrawGamePage(config); break;
        case Page::Controls:      DrawControlsPage(config); controls = true; break;
        case Page::Display:       DrawDisplayPage(config); break;
        case Page::Sound:         DrawSoundPage(config); break;
        case Page::ForceFeedback: DrawForceFeedbackPage(config); break;
        case Page::Emulation:     DrawEmulationPage(config); break;
        case Page::Outputs:       DrawOutputsPage(config); DrawNetworkSection(config); DrawScoreSection(config); break;
        case Page::About:         DrawAboutPage(); break;
        }
        ImGui::EndChild();
        ImGui::EndTabItem();
      }
      if (!controls)
        s_mappingOpen = false;
      ImGui::EndTabBar();
    }
    ImGui::EndChild();

    // Saving, as hikaruloader's: for all games, for this game alone (what differs), or back to the common settings
    ImGui::Separator();
    std::string gameIni = s_game.name + ".ini";
    if (gameFile)
      ImGui::TextDisabled("Settings: %s, and %s for this game's own", settingsFile.c_str(), gameIni.c_str());
    else
      ImGui::TextDisabled("Settings: %s", settingsFile.c_str());
    if (ImGui::Button("Save for all games"))
      s_action = Action::Save;
    ImGui::SetItemTooltip("Into %s. This game's own file, if any, no longer overrides these settings.", settingsFile.c_str());
    ImGui::SameLine();
    std::string alone = "Save for " + s_game.name + " alone";
    if (ImGui::Button(alone.c_str()))
      s_action = Action::SaveForGame;
    ImGui::SetItemTooltip("Only the settings that differ from the common ones, into %s beside it.", gameIni.c_str());
    ImGui::SameLine();
    ImGui::BeginDisabled(!gameFile);
    if (ImGui::Button("Common settings"))
      s_action = Action::UseCommon;
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Removes %s: this game uses the common settings from the next start.", gameIni.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Close"))
      s_closeRequested = true;
    if (!s_status.empty())
      ImGui::TextUnformatted(s_status.c_str());
    ImGui::End();

    DrawNotice();   // a notification still running stays shown, behind the menu (which keeps the focus)
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  }

  namespace
  {
    // The internal resolutions offered: linuxloader's and windowsloader's, with Model 3's own first
    const Size kInternalSizes[] = { { 496, 384 }, { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 1024 },
                                    { 1360, 768 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };

    // DISPLAY_MODE's values (linuxloader's: WINDOW, WINDOW_STRETCH, FULLSCREEN...), as FullScreen, BorderlessFullScreen
    // and Stretch make them
    const char *const kDisplayModes[] = { "Window, square pixels", "Window, stretched", "Full screen", "Full screen, stretched",
                                          "Borderless fullscreen window", "Borderless fullscreen window, stretched" };
  }

  static std::string SizeText(unsigned width, unsigned height, const char *note = "")
  {
    return std::to_string(width) + " x " + std::to_string(height) + note;
  }

  // The size the image is drawn at (InternalWidth and InternalHeight, 0: the size it takes in the window)
  static void DrawInternalResolution(Util::Config::Node &config)
  {
    unsigned width = config["InternalWidth"].ValueAsDefault<unsigned>(0);
    unsigned height = config["InternalHeight"].ValueAsDefault<unsigned>(0);
    bool native = width == 0 || height == 0;
    bool listed = false;
    for (const Size &size : kInternalSizes)
      listed |= size.width == width && size.height == height;
    std::string preview = native ? "Native (the window's)" : SizeText(width, height, listed ? "" : " (custom)");
    if (ImGui::BeginCombo("Internal resolution", preview.c_str()))
    {
      auto choose = [&config](unsigned w, unsigned h)
      {
        config.Set("InternalWidth", w);
        config.Set("InternalHeight", h);
        s_changes |= ChangeLayout;
      };
      if (ImGui::Selectable("Native (the window's)", native))
        choose(0, 0);
      for (const Size &size : kInternalSizes)
      {
        std::string label = SizeText(size.width, size.height, size.width == 496 ? " (Model 3)" : "");
        if (ImGui::Selectable(label.c_str(), !native && size.width == width && size.height == height))
          choose(size.width, size.height);
      }
      ImGui::EndCombo();
    }
    if (s_renderWidth && s_renderHeight)
      ImGui::TextDisabled("Drawn at %u x %u now.", s_renderWidth, s_renderHeight);
    Wrapped("The size the game's image is drawn at: it fits in it at its own shape, then the aspect ratio and the display "
            "mode place it in the window or on the screen. Native: the size it has there. Smaller: lighter for a small "
            "graphics card; larger: smoother edges.");
  }

  // Windowed, full screen or borderless, and the window's size or the screen's resolution
  static void DrawDisplayMode(Util::Config::Node &config)
  {
    bool fullScreen = config["FullScreen"].ValueAsDefault<bool>(false);
    bool borderless = config["BorderlessFullScreen"].ValueAsDefault<bool>(false);
    bool stretch = config["Stretch"].ValueAsDefault<bool>(false);
    int mode = (!fullScreen ? 0 : borderless ? 4 : 2) + (stretch ? 1 : 0);
    if (ImGui::Combo("Display mode", &mode, kDisplayModes, IM_ARRAYSIZE(kDisplayModes)))
    {
      config.Set("FullScreen", mode >= 2);
      if (mode >= 2)
        config.Set("BorderlessFullScreen", mode >= 4);
      config.Set("Stretch", (mode & 1) != 0);
      s_changes |= ChangeWindow;
      fullScreen = mode >= 2;
      borderless = mode >= 4;
    }

    unsigned width = config["XResolution"].ValueAsDefault<unsigned>(496);
    unsigned height = config["YResolution"].ValueAsDefault<unsigned>(384);
    bool desktop = fullScreen && borderless;
    ImGui::BeginDisabled(desktop);
    std::string preview = desktop ? "The desktop's" : SizeText(width, height);
    if (ImGui::BeginCombo(fullScreen ? "Screen resolution" : "Window size", preview.c_str()))
    {
      for (const Size &size : s_resolutions)
      {
        std::string label = SizeText(size.width, size.height, size.width % 496 == 0 && size.width / 496 * 384 == size.height ? " (Model 3)" : "");
        if (ImGui::Selectable(label.c_str(), size.width == width && size.height == height))
        {
          config.Set("XResolution", size.width);
          config.Set("YResolution", size.height);
          s_changes |= ChangeWindow;
        }
      }
      ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    Wrapped("Full screen: the screen switches to the resolution chosen. Borderless: a window without borders covers the "
            "screen, at the desktop's resolution. Stretched: the frame fills the window or the screen, else it keeps its "
            "shape. A window's edges can be dragged to resize it. Alt+Enter: window / full screen.");
  }

  // The frame and how the image fills it, and how the frames are shown
  static void DrawDisplayPage(Util::Config::Node &config)
  {
    DrawInternalResolution(config);
    ImGui::Spacing();

    AspectRatio::Settings current;
    bool known = AspectRatio::Parse(&current, config["AspectRatio"].ValueAsDefault<std::string>("ORIGINAL"));
    int index = -1;
    for (int i = 0; known && i < 7; i++)
    {
      AspectRatio::Settings s;
      AspectRatio::Parse(&s, AspectRatio::kNames[i]);
      if (s.fit == current.fit && s.frameAspect == current.frameAspect)
        index = i;
    }
    if (ImGui::Combo("Aspect ratio", &index, AspectRatio::kLabels, 7))
    {
      config.Set("AspectRatio", std::string(AspectRatio::kNames[index]));
      AspectRatio::Parse(&current, AspectRatio::kNames[index]);
      s_changes |= ChangeLayout;
    }
    if (current.fit == AspectRatio::Fit::Crop)
    {
      Slider(config, "Crop position", "CropPosition", 0, -100, 100, "%d");
      ImGui::TextDisabled("-100: left or top, 0: the middle, 100: right or bottom.");
      bool barrel = config["CropBarrel"].ValueAsDefault<bool>(false);
      if (ImGui::Checkbox("Curve the cropped parts onto the edges", &barrel))
      {
        config.Set("CropBarrel", barrel);
        s_changes |= ChangeLayout;
      }
      if (barrel)
      {
        Slider(config, "Undistorted middle", "BarrelCenter", 60, 0, 100, "%d %%");
        Slider(config, "Curvature radius", "BarrelRadius", 50, 10, 300, "%d %%");
        Wrapped("The whole image stays visible: the middle (in % of the frame) as cropped, the parts the crop would cut "
                "squeezed onto the edges as on a cylinder seen from the front. A small radius bends hard at the edge, a "
                "large one squeezes evenly.");
      }
    }
    Wrapped("Original: the shape of the game's image. Black bars: the frame's shape, with the whole image inside at its "
            "own shape. Stretched: the image fills the frame, deformed. Cropped: the image fills the frame at its own "
            "shape, cut on the sides (or above and below); the crop position moves the part kept.");
    ImGui::Spacing();

    DrawDisplayMode(config);

    ImGui::Separator();
    bool throttle = config["Throttle"].ValueAsDefault<bool>(true);
    char limit[64];
    float refreshRate = config["RefreshRate"].ValueAsDefault<float>(RefreshRate::DEFAULT_HZ);
    if (refreshRate == RefreshRate::NATIVE)
      snprintf(limit, sizeof(limit), "Limit the frame rate (the system's own)");
    else
      snprintf(limit, sizeof(limit), "Limit the frame rate (%.3f Hz)", std::abs(refreshRate));
    if (ImGui::Checkbox(limit, &throttle))
      config.Set("Throttle", throttle);
    bool vsync = config["VSync"].ValueAsDefault<bool>(true);
    if (ImGui::Checkbox("Vertical sync", &vsync))
    {
      config.Set("VSync", vsync);
      s_changes |= ChangeSwapInterval;
    }
    bool fps = config["ShowFrameRate"].ValueAsDefault<bool>(false);
    if (ImGui::Checkbox("Show the frame rate (in the window's title)", &fps))
      config.Set("ShowFrameRate", fps);
    // Over the window, in any display mode (always in full screen); applied when the menu closes, which shows the pointer
    // while it is open
    bool hideCursor = config["HideCursor"].ValueAsDefault<bool>(true);
    if (ImGui::Checkbox("Hide the mouse pointer (shown in this menu)", &hideCursor))
      config.Set("HideCursor", hideCursor);
  }

  unsigned TakeChanges()
  {
    unsigned changes = s_changes;
    s_changes = 0;
    return changes;
  }

  const std::vector<std::string> &ChangedBindings()
  {
    return s_changedBindings;
  }

  Action TakeAction()
  {
    Action action = s_action;
    s_action = Action::None;
    return action;
  }

  void SetStatus(const std::string &status)
  {
    s_status = status;
  }

  void Shutdown()
  {
    Close();
    if (!s_initialized)
      return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    s_initialized = false;
  }
}
