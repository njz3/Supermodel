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
 * ScudFfb.h
 *
 * Scud Race's ENHANCED force feedback (the FFBScud setting): effects added to
 * the drive board's own, worked out once a frame from the player's car in the
 * game's RAM (found in agent mode, 10 December 2026; the car table is the
 * telemetry decoder's, Src/Telemetry/Model3Games.cpp):
 *
 *   0x104002  u16 the game's state: 0x0400 racing
 *   0x181100  the player's car (0x300 bytes a car, 40 cars): position +1C,
 *             orientation +50 (rows right, up, back; the world mirrored),
 *             velocity +78 (m a frame), gear +13C, impact +154 (a float:
 *             3300 on touching a wall, 4400 on a hard hit, held while in
 *             contact, then down 1100 a frame), surfaces +18A (the car) and
 *             +18E, +192, +196, +19A (its wheels: 0-2 tarmac, 3 grass, 4, 5
 *             and 9 the rough gutter by the walls, 6 the orange run-off),
 *             sliding +1C4 (0xFF: one way only, so unused)
 *
 * The parts:
 *   drift      a pull the way the car slides (counter-steer), growing with
 *              the slide angle: in place of the game's own slide (its
 *              torque off by default: game force), or on top of it
 *   scrub      the tyres juddering while they slide (a square wave in the
 *              force, as the Sega Rally 1 FFB mod's)
 *   hits       a thud on a car or wall hit, the way the car was knocked (a car's
 *              found by the car's jolt with a rival touching: the game
 *              leaves the impact at 0 for cars)
 *   scrape     a grind while touching a wall
 *   shove      a pull away from a rival rubbing alongside
 *   rub        a rumble while it rubs
 *   gear       a push at each gear change
 *   landing    a thump landing from a jump (in the air: falling at gravity,
 *              the velocity's y +7C, m a frame)
 *   surfaces   grass (a hum), the gutter (a rough rumble), the run-off (a
 *              buzz), growing with speed
 * and the game's own parts scaled: its torque (game force), its centring
 * spring and its rumble.
 *
 * Signs as the board's force: positive turns the wheel to the right.
 */

#ifndef INCLUDED_SCUDFFB_H
#define INCLUDED_SCUDFFB_H

#include <cstdint>
#include <functional>

struct Game;

class CScudFfb
{
public:
  struct Settings
  {
    int drift = 100, scrub = 50, carHit = 150, wallHit = 110, wallScrape = 35, carShove = 40, carRub = 30, gear = 50;
    int grass = 45, gutter = 50, runoff = 40, landing = 100;
    int gameForce = 0, spring = 100, gameRumble = 100;
  };
  struct Output
  {
    float add = 0.0f;         // added to the board's torque (-1..1)
    float judder = 0.0f;      // the slide's judder (-0.5..0.5, its sign flipping each frame): added last, room kept for it
    float gameScale = 1.0f;   // the board's torque times
    float vibrate = 0.0f;     // the textures' vibration (0..1), played by the wheel
    float vibrateHz = 0.0f;   // at this frequency
    float springScale = 1.0f; // the board's centring spring times
    float rumbleScale = 1.0f; // the board's own vibration times
  };

  // scud and scudau (the same RAM): not Plus nor Deluxe, their tables elsewhere
  static bool Supports(const Game &game);

  void Reset(void);
  // gas: the accelerator, 0..1
  Output Frame(const std::function<uint32_t(uint32_t)> &read32, int wheel, float boardForce, float gas, const Settings &s);

private:
  static float F(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr);
  static unsigned B(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr);
  double Random(void);

  uint64_t m_frame = 0;
  uint32_t m_rng = 0x5C0DACE;
  double m_t = 0.0;
  bool m_have = false;
  double m_vx[4] = {}, m_vz[4] = {};   // the last frames' velocity (m/s), for the hits' way
  double m_ax = 0.0, m_az = 0.0;       // the last frame's acceleration (m/s/s)
  bool m_have2 = false;
  int m_rubFree = 1000;           // frames since a rival last rubbed alongside
  int m_rubFrames = 0;            // frames a rival has rubbed alongside
  char m_hitKind = '-';           // (SCUD_FFB_LOG) the last hit: c car, w wall, k a car's knock, l leaning on one, s a side hit
  double m_sideLatPrev = 0.0;     // the nearest rival's distance across at the last frame (m; 0 none near)
  // hits
  float m_impPrev = 0.0f;
  double m_hitT0 = -1e9, m_hitSign = 0.0, m_hitAmp = 0.0, m_wallSign = 0.0;
  bool m_wall = false;
  int m_contactFrames = 0;
  // the parts, smoothed
  double m_gas = 0.0;   // the accelerator, smoothed
  double m_pull = 0.0, m_scrub = 0.0, m_rub = 0.0, m_shove = 0.0, m_scrape = 0.0;
  double m_hum = 0.0, m_humHz = 23.0, m_gutter = 0.0, m_runoff = 0.0;
  // landings
  bool m_haveVy = false, m_inAir = false;
  double m_vyPrev = 0.0;
  int m_fallRun = 0, m_airFrames = 0;
  double m_landT0 = -1e9, m_landAmp = 0.0;
  // gear
  uint32_t m_gearLast = 0;
  double m_gearT0 = -1e9, m_gearSign = 0.0, m_gearAmp = 0.0;
};

#endif  // INCLUDED_SCUDFFB_H
