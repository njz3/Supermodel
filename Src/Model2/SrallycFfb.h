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
 * SrallycFfb.h
 *
 * Sega Rally Championship's ENHANCED force feedback (FFBSrallyc): effects added
 * to the drive board's own force from the game's state, once a frame, as the
 * Sega Rally PC port's ffb_extras mod has them:
 *
 *   landings   a thud when the car comes down from a jump, stronger the faster
 *              it falls (0x214250 the frames in the air, car 0's height)
 *   walls      the same thud on the game's wall hit (0x2142C8 = 1) or its
 *              crash sound, away from the side hit (0x2142D0 signed impact);
 *              a scrape while the car grinds along it (still 1 or 2)
 *   cars       the thud on a rival's contact (the game's own push on your car,
 *              0x500020 x y z, 0 unless a rival touches; its crash sound
 *              AE 21 01 a backup), away from the rival; while touching, a rub
 *              and the shove: the wheel pulled the way the rival pushes
 *   surfaces   from the surfaces under the wheels (0x214208, a bit each):
 *              stones on dirt (knocks, and a gravel buzz the wheel plays,
 *              faster and rougher sliding), a drag and squelch in mud, a hum
 *              on grass, a judder on tarmac only while sliding (0x214254, the
 *              tyres' slip, the car's drift angle, the front tyres'
 *              scrub in a tight turn, or pulling away);
 *              the buzz and the hum as the wheel's vibration, at their own
 *              frequencies (not held to the frame rate)
 *   gears      a push and back at each change (0x2142EC, the gear's ratio)
 *   air        the board's force lightened in the air
 *
 * Only in a race (0x2020AC = 3, or 5 after the first game). Signs as the board's force: positive turns
 * the wheel right.
 */

#ifndef INCLUDED_SRALLYCFFB_H
#define INCLUDED_SRALLYCFFB_H

#include <cstdint>
#include <functional>

struct Game;

class CSrallycFfb
{
public:
  struct Settings
  {
    int landing = 200, wallHit = 140, carHit = 160, carRub = 12, gear = 70;
    int stones = 55, gravel = 50, mud = 35, grass = 40, judder = 25, air = 25, carShove = 40, wallScrape = 30, gameForce = 100;
  };
  struct Output
  {
    float add = 0.0f;       // added to the board's force (-1..1 its full force)
    float judder = 0.0f;    // the tarmac's judder, its sign flipping each frame: added last, room kept for it
    float gameScale = 1.0f; // the board's own force times this (0 while a thud plays, light in the air)
    float vibrate = 0.0f;   // the textures' vibration (0..1), played by the wheel
    float vibrateHz = 0.0f; // at this frequency
  };

  // srallyc, srallycb and srallycdx (the same RAM): not srallycc nor srallycdxa, which have variables moved in the
  // scratch RAM (Src/Telemetry/Model2Games.cpp), those read here not found yet
  static bool Supports(const Game &game);

  void Reset(void);
  // After the main board's frame: the game's state (read32 a word of its memory), the wheel and the accelerator (0-255), the
  // board's last force (-1..1)
  Output Frame(const std::function<uint32_t(uint32_t)> &read32, int wheel, int gas, float boardForce, const Settings &s);

private:
  float F(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr);
  double Random(void);
  void Thud(double sign, double amp, double ms);

  uint64_t m_frame = 0;
  uint32_t m_rng = 12345;
  double m_t = 0.0;                     // ms
  // thud (landings, walls, cars): held off, then sign * amp at 1, -0.8, 0.4 over three parts of ms / 2
  double m_thudT0 = -1e9, m_thudAmp = 0.0, m_thudSign = 1.0, m_thudMs = 100.0;
  double m_wallThudT = -1e9, m_lastCarHitT = -1e9;
  double m_gearT0 = -1e9, m_gearAmp = 0.0, m_gearSign = 1.0, m_gearT = -1e9;
  uint32_t m_gearLast = 0, m_wallPrev = 0;
  int m_wallFrames = 0;
  double m_wallSign = 1.0, m_scrape = 0.0, m_shove = 0.0;
  int m_sndLast = -1;
  // air and landings
  double m_airK = 1.0;
  bool m_wasAir = false;
  uint32_t m_maxAir = 0;
  float m_yHist[4] = {}, m_yLast = 1e9f;
  double m_yT[4] = {};
  // speed (units a second) from car 0's position
  float m_spLast[2] = {};
  double m_spT = 0.0, m_speed = 0.0;
  // textures
  double m_hum = 0.0, m_wob = 0.0, m_jud = 0.0, m_drift = 0.0, m_scrub = 0.0, m_yaw = 0.0, m_lastHead = 0.0, m_pull = 0.0, m_mudSq = 0.0, m_mudSqTo = 0.0, m_mudSqT = 0.0;
  double m_buzz = 0.0, m_buzzHz = 30.0, m_humHz = 23.0;
  bool m_pulling = true;
  int m_grit = 0;
  double m_gritV = 0.0;
  int m_lastWheel = -1;
  double m_rimV = 0.0;
  // cars: car 0's heading, the contact push
  float m_lastPos[2] = {};
  bool m_touching = false;
  double m_headX = 1.0, m_headZ = 0.0, m_rub = 0.0;
};

#endif  // INCLUDED_SRALLYCFFB_H
