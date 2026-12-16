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
 * DirtFfb.h
 *
 * Dirt Devils' ENHANCED force feedback (the FFBDirt setting): the wheel's force worked out from the player's car in
 * the game's RAM, after the way Gaelco's ATV Track drives its handlebar motor (logged from the game: one torque, no
 * rumble, everything weighed by how hard the front wheels press on the ground):
 *
 *   - a centring spring and a pull toward the counter-steer in a slide, both times the front wheels' load: light
 *     over a crest or with the nose up, limp in the air, heavy in a compression
 *   - kicks from the front wheels' load against each other: a bump or a rut under one front wheel pushes the wheel
 *     to its side
 *   - landings: a slam as the car comes down from a jump (the ground stopping its fall), and a thud (a 20 Hz vibration dying out
 *     over a quarter of a second), growing with the fall and the speed
 *   - wall hits: a kick away from the wall
 *   - car hits: a kick away from the rival touched, stronger with the speed they meet at
 *
 * The drive board's own torque, spring and rumble are scaled (FFBDirtGameForce, FFBDirtSpring, FFBDirtGameRumble;
 * none by default: ENHANCED is the force), its friction too (FFBDirtGameFriction, 10 % by default: more hides the
 * bumps and the centring), and the effects added (CWheelBoard::SetExtras). Only during a race: the time left
 * (0x228EC2) running and the speed (0x25B2AA) shown.
 *
 * The car (dirtdvls, and its USA, Australian, Japanese versions): velocity 0x224B5C
 * (x, y, z floats, 0.0608 m units a frame), heading s16 0x224A46 (negated: 65536 a turn, growing turning right, the
 * car's forward (sin, cos) of it in x, z), the steering s32 0x224A6C (+-8192, the input squared, > 0 right), the
 * wheels' suspension 0x224AA0 + 0x14 n + 0x10 (floats, -3 hanging fully out, in the air, to 0 fully in, about
 * -0.8 standing, -2.1 driving; 0 and 2 the right wheels, 1 and 3 the left, 0 and 1 the fronts), wall hits 0x228F5C (s32 frames left of
 * the hit, 30 a hard one, 14 a light one or a scrape, -1 none) and their side 0x228F74 (s32 +0x3000 left, -0x3000
 * right). Car hits 0x228F80 (s32 frames left, 30 at a hit; a record as the walls': its side at +0x18 does not
 * always match the rival's) found against the rivals, 8 records of 0x140 bytes from the player's (position
 * 0x224A34, velocity at +0x128).
 *
 * Signs as the board's force: positive turns the wheel to the right.
 */

#ifndef INCLUDED_DIRTFFB_H
#define INCLUDED_DIRTFFB_H

#include <cstdint>
#include <functional>

struct Game;

class CDirtFfb
{
public:
  struct Settings
  {
    int centring = 80, slide = 80, bumps = 80, landing = 100, wallHit = 100, carHit = 100;
    int gameForce = 0, spring = 0, gameRumble = 0, gameFriction = 10;
  };
  struct Output
  {
    float add = 0.0f;         // added to the board's torque (-1..1)
    float gameScale = 1.0f;   // the board's torque times
    float vibrate = 0.0f;     // a vibration (0..1), played by the wheel: the landings' thud
    float vibrateHz = 0.0f;   // at this frequency
    float springScale = 1.0f; // the board's centring spring times
    float rumbleScale = 1.0f; // the board's own vibration times
    float frictionScale = 1.0f; // the board's friction times
  };

  static bool Supports(const Game &game);

  void Reset(void);
  // wheel: the steering as the game reads it, 0 (full left) to 255 (full right)
  Output Frame(const std::function<uint32_t(uint32_t)> &read32, int wheel, const Settings &s);

private:
  static float F(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr);
  static int32_t S32(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr);
  static unsigned U16(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr);

  uint64_t m_frame = 0;
  // a race: the time left running lately
  unsigned m_timeLast = 0;
  int m_timeStill = 1000;
  // the front's load (1 at rest, smoothed a little) and the fronts' difference, its slow part
  double m_load = 1.0, m_diffSlow = 0.0;
  // the parts, smoothed
  double m_centre = 0.0, m_slide = 0.0, m_bump = 0.0;
  // landings: frames in the air, frames left to land in after; the fastest fall in the air (m/s), the last vertical
  // speed (m/s, > 0 up)
  int m_airRun = 0, m_landArmed = 0;
  double m_descent = 0.0, m_vyPrev = 0.0;
  bool m_haveVy = false;
  double m_landT0 = -1e9, m_landAmp = 0.0, m_landSign = 1.0;
  // wall and car hits
  int32_t m_wallPrev = -1, m_carPrev = -1;
  double m_hitT0 = -1e9, m_hitAmp = 0.0, m_hitSign = 0.0;
};

#endif  // INCLUDED_DIRTFFB_H
