/**
 ** Supermodel
 ** A Sega Model 3 Arcade Emulator.
 ** Copyright 2011 Bart Trzynadlowski, Nik Henson 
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
 * IEmulator.h
 * 
 * Header file defining the emulator interface, IEmulator.
 */

#ifndef INCLUDED_IEMULATOR_H
#define INCLUDED_IEMULATOR_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class CBlockFile;
class CDriveBoard;
struct Game;
struct ROMSet;
class IRender2D;
class IRender3D;
class SuperAA;

/*
 * IEmulator:
 *
 * Interface (abstract base class) for emulation.
 */
class IEmulator
{
public:
  /*
   * SaveState(SaveState):
   *
   * Saves an image of the current state. Must never be called while emulator
   * is running (i.e., inside RunFrame()).
   *
   * Parameters:
   *    SaveState   Block file to save state information to.
   */
  virtual void SaveState(CBlockFile *SaveState) = 0;

  /*
   * LoadState(SaveState):
   *
   * Loads and resumes execution from a state image. Modifies data that may
   * be used by multiple threads -- use with caution and ensure threads are
   * not accessing data that will be touched, this can be done by calling
   * PauseThreads beforehand. Must never be called while emulator is running
   * (inside RunFrame()).
   *
   * Parameters:
   *    SaveState   Block file to load state information from.
   */
  virtual void LoadState(CBlockFile *SaveState) = 0;

  /*
   * SupportsSaveStates(void):
   *
   * Returns:
   *    True if SaveState() and LoadState() are supported. If false, do not
   *    call them.
   */
  virtual bool SupportsSaveStates(void) const = 0;

  /*
   * SaveNVRAM(NVRAM):
   *
   * Saves an image of the current non-volatile memory state.
   *
   * Parameters:
   *    NVRAM   Block file to save NVRAM to.
   */
  virtual void SaveNVRAM(CBlockFile *NVRAM) = 0;

  /*
   * LoadNVRAM(NVRAM):
   *
   * Loads a non-volatile memory state.
   *
   * Parameters:
   *    NVRAM   Block file to load NVRAM state from.
   */
  virtual void LoadNVRAM(CBlockFile *NVRAM) = 0;
  
  /*
   * ClearNVRAM(void):
   *
   * Clears all non-volatile memory.
   */
  virtual void ClearNVRAM(void) = 0;

  /*
   * GetBackupRAM(size):
   *
   * The battery-backed memory where the games keep their settings and scores,
   * as SaveNVRAM() writes it (ScoreSync.h). Must never be used while the
   * emulator is running (inside RunFrame()).
   *
   * Parameters:
   *    size    Set to its size in bytes (0 if none).
   *
   * Returns:
   *    The memory itself, or nullptr if the system gives none.
   */
  virtual uint8_t *GetBackupRAM(size_t *size)
  {
    *size = 0;
    return nullptr;
  }

  /*
   * InMainRAM(address, length):
   *
   * Whether that whole range of the main CPU's address space is its working
   * RAM: neither a ROM nor a device, where a read alone can have an effect.
   */
  virtual bool InMainRAM(uint32_t address, size_t length) const
  {
    return false;
  }
  
  /*
   * RunFrame(void):
   *
   * Runs one video frame.
   */
  virtual void RunFrame(void) = 0;

  /*
   * RenderFrame(void):
   *
   * Renders one video frame.
   */
  virtual void RenderFrame(void) = 0;

  /*
   * Reset(void):
   *
   * Resets the system. Does not modify non-volatile memory.
   */
  virtual void Reset(void) = 0;

  /* 
   * GetGame(void):
   *
   * Returns:
   *    A reference to the presently loaded game's information structure (which
   *    will be blank if no game has yet been loaded).
   */
  virtual const Game &GetGame(void) const = 0;

  /*
   * GetNativeRefreshRateHz(void):
   *
   * Returns:
   *    The refresh rate of the emulated system's display, in Hz: the rate at
   *    which RunFrame() runs in real time. It does not read the RefreshRate
   *    setting. It can be called before Init().
   */
  virtual double GetNativeRefreshRateHz(void) const = 0;

  /*
   * AttachRenderers(Render2DPtr, Render3DPtr):
   *
   * Attaches the renderers to the appropriate device objects. Call it after
   * Init(). Call it again when the renderers are replaced (for example, when
   * the OpenGL context is created again).
   *
   * Other dependencies (inputs, outputs, console input, network server) go to
   * the constructor of each emulator.
   *
   * Parameters:
   *    Render2DPtr   Pointer to a 2D layer renderer object (the type that
   *                  the emulator needs: CRender2D for Model 3,
   *                  CPro1000Render2D for the Pro-1000).
   *    Render3DPtr   Same as above but for a 3D renderer.
   */
  virtual void AttachRenderers(IRender2D *Render2DPtr, IRender3D *Render3DPtr, SuperAA *superAA) = 0;

  /*
   * Init(game, rom_set):
   *
   * One-time initialization of the context. Allocates memory, initializes
   * the devices, copies in the provided ROMs, and configures the hardware
   * for the game (for example, the stepping). Must be called prior to all
   * other members.
   *
   * NOTE: Command line settings will not have been applied here yet.
   *
   * Parameters:
   *    game      Game information.
   *    rom_set   ROMs.
   *
   * Returns:
   *    OKAY is successful, otherwise FAILED if a non-recoverable error
   *    occurred. Prints own error messages.
   */
  virtual Result Init(const Game &game, const ROMSet &rom_set) = 0;

  /*
   * PauseThreads(void):
   *
   * Flags that any running threads should pause and waits for them to do so.
   * Should be used before invoking any method that accesses the internal 
   * state, eg LoadState or SaveState.
   */
  virtual bool PauseThreads(void) = 0;

  /*
   * ResumeThreads(void):
   *
   * Flags that any paused threads should resume running.
   */
  virtual bool ResumeThreads(void) = 0;

  /*
   * GamePatch, GetGamePatches(void), SetGamePatch(key, enable):
   *
   * The patches the emulator offers for the game loaded (changes to the
   * game's program and data that bring back what its ROMs hold but its menus
   * do not show), each turned on or off by a setting of the game's section
   * (its key), at start-up and from the in-game menu. Set from the menu: from
   * the next frame, as the patch allows (see each).
   */
  struct GamePatch
  {
    std::string key;            // the setting (in the game's section)
    std::string label;          // its check box
    std::string description;    // what it does, when it takes effect
    bool enabled = false;
  };
  virtual std::vector<GamePatch> GetGamePatches(void) const
  {
    return {};
  }
  virtual bool SetGamePatch(const std::string &key, bool enable)
  {
    (void)key;
    (void)enable;
    return false;
  }

  /*
   * GetDriveBoard(void):
   *
   * Returns:
   *    The game's drive board (its DIP switches, in the in-game menu), or
   *    nullptr when it has none.
   */
  virtual CDriveBoard *GetDriveBoard(void)
  {
    return nullptr;
  }

  /*
   * ~IEmulator(void):
   *
   * Destructor. Must free all resources.
   */
  
  virtual ~IEmulator(void)
  {
  }
};

#endif  // INCLUDED_IEMULATOR_H
