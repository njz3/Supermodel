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
 * SrallycFfb.cpp
 *
 * Sega Rally Championship's ENHANCED force feedback: see SrallycFfb.h. Worked out
 * in the PC port's sign (positive pushes the wheel left), turned round at the
 * end.
 */

#include "SrallycFfb.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Game.h"

namespace
{
  constexpr double FRAME_MS = 1000.0 / 57.5;   // Model 2's frame
  constexpr double DRIFT_FROM = 10.0, DRIFT_FULL = 20.0;   // degrees
  constexpr double SCRUB_FROM = 6.0, SCRUB_FULL = 14.0;   // degrees, the front tyres'
  constexpr double LOCK = 0.40, AXLE = 1.25;   // the front wheels at full lock (rad), the front axle ahead of the middle (m)
  constexpr uint32_t AIR = 0x214250, SURFACE = 0x214208, SLIDE = 0x214254, WALL = 0x2142C8, IMPACT = 0x2142D0,
                     GEAR = 0x2142EC, COURSE = 0x214354, GAME_STATE = 0x2020AC, SOUND_RING = 0x20B100, SOUND_WRITE = 0x20B184, CARS = 0x500000;
}

bool CSrallycFfb::Supports(const Game &game)
{
  return game.name == "srallyc" || game.name == "srallycb" || game.name == "srallycdx";
}

void CSrallycFfb::Reset(void)
{
  *this = CSrallycFfb();
}

float CSrallycFfb::F(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr)
{
  uint32_t u = read32(addr);
  float f;
  memcpy(&f, &u, 4);
  return f;
}

double CSrallycFfb::Random(void)
{
  m_rng = m_rng * 1664525u + 1013904223u;
  return (m_rng >> 8) / double(1 << 24);
}

void CSrallycFfb::Thud(double sign, double amp, double ms)
{
  m_thudSign = sign, m_thudAmp = amp, m_thudMs = ms, m_thudT0 = m_t;
}

CSrallycFfb::Output CSrallycFfb::Frame(const std::function<uint32_t(uint32_t)> &read32, int wheel, int gas, float boardForce,
                                       const Settings &s)
{
  Output out;
  m_t = double(m_frame++) * FRAME_MS;
  const double t = m_t;
  const double game = -boardForce;   // the PC port's sign
  // A race: the game's state 0x2020AC is 3 in the first game since boot, 5 in the later ones (0 the attract mode, 1-2
  // the menus, 9 and 12 after a game is over)
  uint32_t state = read32(GAME_STATE);
  if (state != 3 && state != 5)
  {
    m_sndLast = -1, m_gearLast = 0, m_wasAir = false, m_maxAir = 0, m_touching = false, m_airK = 1.0;
    m_speed = m_spT = 0.0, m_wallFrames = 0;   // (the next race starts from a standstill)
    m_hum = m_wob = m_jud = m_drift = m_scrub = m_yaw = m_pull = m_rub = m_shove = m_scrape = m_buzz = 0.0;
    m_lastWheel = wheel;
    return out;
  }

  auto carHit = [&]()   // the crash sound with no push seen: the way the wheel is pushed
  {
    m_lastCarHitT = t;
    Thud(game < 0 ? -1.0 : 1.0, s.carHit / 100.0 * 0.85, 100.0);
  };
  auto wallThud = [&]()
  {
    if (!s.wallHit || t - m_wallThudT < 400 || t - m_thudT0 < 300)
      return;
    int imp = (int) read32(IMPACT), ai = std::abs(imp);
    double sign = ai >= 8 ? (imp < 0 ? 1.0 : -1.0) : (game < 0 ? -1.0 : 1.0);
    Thud(sign, s.wallHit / 100.0 * (0.6 + 0.4 * std::min(ai / 60.0, 1.0)), 100.0);
    m_wallThudT = t, m_wallSign = sign;
  };

  // The game's sound commands: crash sounds AE 21 01 (cars) and AE 21 00 / 02 (walls)
  {
    int w = int(read32(SOUND_WRITE) & 0x7F);
    if (m_sndLast < 0)
      m_sndLast = w;
    uint8_t by[128];
    int n = 0;
    while (m_sndLast != w && n < 128)
    {
      uint32_t a = SOUND_RING + m_sndLast;
      by[n++] = uint8_t(read32(a & ~3u) >> (8 * (a & 3)));
      m_sndLast = (m_sndLast + 1) & 0x7F;
    }
    for (int i = 0; i + 2 < n; i++)
      if (by[i] == 0xAE && by[i + 1] == 0x21)
      {
        if (by[i + 2] == 0x01 && s.carHit && t - m_lastCarHitT > 400)
          carHit();
        else if (by[i + 2] == 0x00 || by[i + 2] == 0x02)
          wallThud();
      }
  }
  // The game's wall state: 1 a hit (some come with no crash sound)
  {
    uint32_t w = read32(WALL);
    if (w == 1 && m_wallPrev != 1)
      wallThud();
    m_wallPrev = w;
    // grinding along it on the ground (1 in contact, 2 scraping; 3 the end): after the hit's first frames, a scrape the
    // faster you go, leaning away from the wall
    if ((w == 1 || w == 2) && read32(AIR) < 4)
      m_wallFrames++;
    else
      m_wallFrames = 0;
    double target = m_wallFrames > 4 ? s.wallScrape / 100.0 * std::min(m_speed / 25.0, 1.0) : 0.0;
    m_scrape += (target - m_scrape) * (target > m_scrape ? 0.5 : 0.25);
  }
  // Car 0's position: speed, heading, height for the landings
  float pos[1][3];
  for (int c = 0; c < 3; c++)
    pos[0][c] = F(read32, CARS + 0x14 + 4 * c);
  if (pos[0][0] != m_spLast[0] || pos[0][2] != m_spLast[1])
  {
    double dx = pos[0][0] - m_spLast[0], dz = pos[0][2] - m_spLast[1], dt = (t - m_spT) / 1000.0, d = std::sqrt(dx * dx + dz * dz);
    if (m_spT > 0 && dt > 0.005 && dt < 0.2 && d < 10)
      m_speed += (d / dt - m_speed) * 0.3;
    m_spLast[0] = pos[0][0], m_spLast[1] = pos[0][2], m_spT = t;
  }
  else if (t - m_spT > 60.0)   // not moved for a few frames: stopped
    m_speed *= 0.7;
  if (pos[0][1] != m_yLast)
  {
    for (int i = 3; i > 0; i--)
      m_yHist[i] = m_yHist[i - 1], m_yT[i] = m_yT[i - 1];
    m_yHist[0] = pos[0][1], m_yT[0] = t, m_yLast = pos[0][1];
  }

  // Landings: a thud the longer the jump (8 frames or more), stronger the faster the fall (1.5 units a second or
  // less 55 %, 8 or more full)
  uint32_t air = read32(AIR);
  bool inAir = air >= 4;
  if (air > m_maxAir && air < 1000)
    m_maxAir = air;
  if (inAir != m_wasAir)
  {
    if (!inAir && s.landing && m_maxAir >= 8)
    {
      double fall = 0.0;
      if (m_yT[3] > 0 && t - m_yT[3] > 20 && t - m_yT[3] < 200)
        fall = (m_yHist[3] - pos[0][1]) * 1000.0 / (t - m_yT[3]);
      double k = 0.55 + 0.45 * std::clamp((fall - 1.5) / 6.5, 0.0, 1.0);
      double sign = game < -0.046 ? -1.0 : 1.0;
      Thud(sign, s.landing / 100.0 * k, 800.0 / 6.0);
    }
    if (!inAir)
      m_maxAir = 0;
    m_wasAir = inAir;
  }
  double airTarget = inAir ? s.air / 100.0 : 1.0;
  if (m_airK > airTarget)
    m_airK = std::max(airTarget, m_airK - FRAME_MS / 80.0);
  else if (m_airK < airTarget)
    m_airK = std::min(airTarget, m_airK + FRAME_MS / 30.0);

  // Gear changes: a push and back over 100 ms, the way up for a higher gear (a lower ratio)
  {
    uint32_t g = read32(GEAR);
    if (g != m_gearLast)
    {
      if (m_gearLast && g && t - m_gearT > 150 && s.gear)
      {
        float fa, fb;
        memcpy(&fa, &m_gearLast, 4), memcpy(&fb, &g, 4);
        bool up = fa > 0.05f && fa < 50 && fb > 0.05f && fb < 50 ? fb < fa : int(g) < int(m_gearLast);
        m_gearSign = up ? 1.0 : -1.0, m_gearAmp = s.gear / 100.0 * (up ? 1.0 : 0.8), m_gearT0 = t;
      }
      m_gearLast = g, m_gearT = t;
    }
  }

  // Surfaces: a bit each in 0x214208. Grass (6) hums, dirt (2; Lakeside's is mud) is stones, mud (3) drags and
  // squelches, the rest is tarmac and judders while sliding (0 the start's, 1 most of Mountain's road)
  {
    uint32_t surf = read32(SURFACE);
    bool grounded = air < 4;
    bool lakeside = (read32(COURSE) & 3) == 3;
    double k = std::min(m_speed / 25.0, 1.0);
    double hum = 0, stones = 0, wob = 0, jud = 0, gravel = 0;
    for (int i = 0; i < 16; i++)
    {
      if (!grounded || !(surf >> i & 1))
        continue;
      if (i == 6) hum = std::max(hum, s.grass / 100.0);
      else if (i == 2 && !lakeside) stones = std::max(stones, s.stones / 100.0), gravel = s.gravel / 100.0;
      else if (i == 3 || i == 2) wob = std::max(wob, s.mud / 100.0);
      else jud = std::max(jud, s.judder / 100.0);
    }
    m_hum += (hum * k - m_hum) * 0.3;
    // the wheel's speed (in the PC's axis units a second) for the mud's drag
    if (wheel >= 0 && m_lastWheel >= 0)
      m_rimV += ((wheel - m_lastWheel) * 257.0 * 1000.0 / FRAME_MS - m_rimV) * 0.5;
    m_lastWheel = wheel;
    if (t >= m_mudSqT)
      m_mudSqTo = 2.0 * Random() - 1.0, m_mudSqT = t + 80 + 90 * Random();
    m_mudSq += (m_mudSqTo - m_mudSq) * 0.24;
    m_wob += (wob * (0.5 + 0.5 * k) - m_wob) * 0.16;
    float slf = F(read32, SLIDE);
    double sl = (slf > 0 && slf < 5) ? std::min(slf / 0.2, 1.0) : 0.0;
    // the tarmac's judder: the game's slide (0x214254) is its tyres' slip under power, high pulling away and 0.01 once
    // the car is well sideways; so the drift's angle too, where the car points (+3C) against where it goes: from
    // DRIFT_FROM degrees, full at DRIFT_FULL, at any speed the car really moves at. And the front tyres' scrub in a turn
    // tighter than they can take, the car hardly sideways: the angle they are turned to against the way they go
    {
      double dx = pos[0][0] - m_lastPos[0], dz = pos[0][2] - m_lastPos[1], d = std::sqrt(dx * dx + dz * dz);
      if (d > 0.02 && d < 5)
      {
        const double DEG = 180.0 / 3.14159265358979;
        double h = F(read32, CARS + 0x3C), a = std::atan2(-dx, dz) - h, turn = h - m_lastHead;   // (both + to the left)
        a = std::atan2(std::sin(a), std::cos(a)), turn = std::atan2(std::sin(turn), std::cos(turn)) * 1000.0 / FRAME_MS;
        m_lastHead = h;
        m_yaw += ((std::fabs(turn) < 6.0 ? turn : 0.0) - m_yaw) * 0.3;
        double steer = wheel >= 0 ? (0x80 - wheel) / 128.0 * LOCK : 0.0;
        double front = std::fabs(a) < 1.57 ? std::fabs(steer - a - AXLE * m_yaw / std::max(m_speed, 3.0)) * DEG : 0.0;
        // (from 15 km/h, full from 35: a car creeping at full lock turns without scrubbing; none past 145 km/h or with the
        // wheel turned little: a fast bend, taken nose in with grip, reads as much)
        m_scrub = std::clamp((front - SCRUB_FROM) / (SCRUB_FULL - SCRUB_FROM), 0.0, 1.0) * std::clamp((m_speed - 4.2) / 5.5, 0.0, 1.0)
                * std::clamp((40.0 - m_speed) / 12.0, 0.0, 1.0) * std::clamp((std::fabs(steer) / LOCK - 0.3) / 0.25, 0.0, 1.0);
        a = std::fabs(a) * DEG;
        a = std::min(a, 180.0 - a);   // (rolling backwards is no slide)
        m_drift = std::clamp((a - DRIFT_FROM) / (DRIFT_FULL - DRIFT_FROM), 0.0, 1.0) * std::clamp((m_speed - 1.5) / 2.5, 0.0, 1.0);
      }
      else if (m_speed < 1.5 || d >= 5)
        m_drift = m_scrub = 0.0;
      // Pulling away from a standstill: the game's slide only comes with the pedal floored in a low gear. From 40 % of
      // the pedal, full at 80, until 50 km/h or the pedal is let go
      double pedal = std::clamp((gas / 255.0 - 0.4) / 0.4, 0.0, 1.0);
      if (m_speed < 0.6)
        m_pulling = true;
      else if (m_speed > 14.0 || (pedal <= 0.0 && m_speed > 3.0))
        m_pulling = false;
      m_pull = m_pulling && m_speed > 0.3 ? pedal * std::clamp((14.0 - m_speed) / 6.0, 0.0, 1.0) : 0.0;
    }
    m_jud += (jud * std::max(sl * (0.5 + 0.5 * k), std::max({ m_drift, 0.8 * m_scrub, 0.8 * m_pull }) * (0.75 + 0.25 * k)) - m_jud) * 0.42;
    // gravel: a buzz the wheel plays itself, none standing, 30 Hz rolling, up to 48 Hz and half as strong again in a full slide, its
    // strength and pitch shaken every frame so it grinds rather than hums
    double buzz = gravel * k * (1.0 + 0.5 * sl) * (0.7 + 0.3 * Random());
    m_buzz += (buzz - m_buzz) * 0.5;
    m_buzzHz = 30.0 + 18.0 * sl + 8.0 * (Random() - 0.5);
    // grass: the PC mod's 23 and 37 Hz hum, the one or the other a few frames at a time
    if ((m_frame & 3) == 0)
      m_humHz = Random() < 0.6 ? 23.0 : 37.0;
    // stones: a knock of one frame and back, more often sliding
    if (m_grit > 0)
      m_grit--;
    else if (stones > 0 && Random() < std::min(0.37 * k * (1 + 1.5 * sl), 0.8))
    {
      m_gritV = (Random() < 0.5 ? 1 : -1) * stones * (0.6 + 0.4 * Random()) * (0.5 + 0.5 * k);
      m_grit = 2;
    }
  }

  // Cars: the game's own contact push on your car (its record +20, x y z; 0 unless a rival touches). A thud as it
  // starts, away from the rival, stronger the harder the push; a rub while it lasts
  {
    if (pos[0][0] != m_lastPos[0] || pos[0][2] != m_lastPos[1])
    {
      double hx = pos[0][0] - m_lastPos[0], hz = pos[0][2] - m_lastPos[1], hl = std::sqrt(hx * hx + hz * hz);
      if (hl > 0.02 && hl < 5)
        m_headX = hx / hl, m_headZ = hz / hl;
      m_lastPos[0] = pos[0][0], m_lastPos[1] = pos[0][2];
    }
    double px = F(read32, CARS + 0x20), pz = F(read32, CARS + 0x28);
    double push = std::sqrt(px * px + pz * pz);
    bool touching = push > 0.001 && push < 10;
    if (touching && !m_touching && s.carHit && t - m_lastCarHitT > 400)
    {
      // across: + the push to your right (the rival on your left)
      double across = m_headX * pz - m_headZ * px;
      m_lastCarHitT = t;
      double k = std::clamp(0.85 + push, 0.85, 1.0);
      double sign = std::fabs(across) > 0.3 * push ? (across > 0 ? -1.0 : 1.0) : (game < 0 ? -1.0 : 1.0);
      Thud(sign, s.carHit / 100.0 * k, 100.0);
    }
    m_touching = touching;
    m_rub = touching ? s.carRub / 100.0 : 0.0;
    // the shove: while a rival leans on you, the wheel pulled the way it pushes your car, with the push
    double across = m_headX * pz - m_headZ * px;
    double shove = touching ? -std::clamp(across / 0.15, -1.0, 1.0) * s.carShove / 100.0 : 0.0;
    m_shove += (shove - m_shove) * 0.35;
  }

  // The mix
  double v = 0.0;
  out.gameScale = float(m_airK * s.gameForce / 100.0);
  double dl = t - m_thudT0, sw = m_thudMs / 2;
  bool thud = dl >= 0 && dl < 3 * sw;
  if (thud)
  {
    out.gameScale = 0.0f;
    v = m_thudSign * m_thudAmp * (dl < sw ? 1.0 : dl < 2 * sw ? -0.8 : 0.4);
  }
  double dg = t - m_gearT0;
  if (dg >= 0 && dg < 100.0)
    v += m_gearSign * m_gearAmp * (dg < 50.0 ? 1.0 : -0.6);
  // the textures go quiet during a thud, so it comes through clean
  bool odd = (m_frame & 1) != 0;
  if (!(dl >= 0 && dl < 1.5 * m_thudMs + 50))
  {
    // the wheel's vibration: the stronger of the grass hum and the gravel buzz
    struct { double amp, hz; } tex[2] = { { m_hum, m_humHz }, { m_buzz, m_buzzHz } };
    for (const auto &x : tex)
      if (x.amp > out.vibrate)
        out.vibrate = float(std::min(x.amp, 1.0)), out.vibrateHz = float(x.hz);
    if (m_jud > 0.001)
      out.judder = float((odd ? -1 : 1) * m_jud);
    if (m_grit == 2)
      v += m_gritV;
    else if (m_grit == 1)
      v -= m_gritV * 0.7;
    if (m_wob > 0.001)
    {
      // the drag only against turning away from the centre (the wheel's value away from 80): the game's centring
      // brings the wheel back undamped
      double d = std::clamp(m_rimV / 20000.0, -1.0, 1.0);
      if (wheel >= 0 && (wheel - 0x80) * d <= 0)
        d = 0.0;
      v += d * m_wob * 0.9 + m_mudSq * m_wob * 0.5;
    }
  }
  v += m_shove;
  if (m_scrape > 0.001)
    v += m_wallSign * m_scrape * 0.35 + (odd ? 1 : -1) * m_scrape * (0.6 + 0.4 * Random());
  if (m_rub > 0)
    v += (odd ? -1 : 1) * m_rub;
  out.add = float(-v);
  // SRALLYC_FFB_LOG=1 (environment): the parts every frame of a race, on stderr
  static const bool log = getenv("SRALLYC_FFB_LOG") != nullptr;
  if (log)
    fprintf(stderr, "srallyc %llu speed %.1f slide %.2f drift %.2f scrub %.2f pull %.2f surf %x air %u wall %u push %.3f | wheel %d board %.2f add %.3f scale %.2f vib %.2f %.0fHz (hum %.2f buzz %.2f) jud %.2f shove %.2f scrape %.2f\n",
            (unsigned long long) m_frame, m_speed, (double) F(read32, SLIDE), m_drift, m_scrub, m_pull, read32(SURFACE) & 0xFFFF, air, read32(WALL),
            std::sqrt(double(F(read32, CARS + 0x20)) * F(read32, CARS + 0x20) + double(F(read32, CARS + 0x28)) * F(read32, CARS + 0x28)),
            wheel, boardForce, out.add, out.gameScale, out.vibrate, out.vibrateHz, m_hum, m_buzz, m_jud, m_shove, m_scrape);
  return out;
}
