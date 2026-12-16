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
 * DirtFfb.cpp
 *
 * Dirt Devils' ENHANCED force feedback: see DirtFfb.h.
 */

#include "DirtFfb.h"
#include "Game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
  constexpr double FPS = 57.524, FRAME_MS = 1000.0 / FPS;
  constexpr double UNIT = 0.0608;   // m, the game's unit
  constexpr double PI = 3.14159265358979323846;
  constexpr double REST = 0.9;      // a front wheel's suspension driving, in (its median; 2.2 standing, 3 fully in)
  constexpr uint32_t VELOCITY = 0x224B5C, HEADING = 0x224A44, STEERING = 0x224A6C, WHEELS = 0x224AB0, WHEEL_STRIDE = 0x14;
  constexpr uint32_t TIME_LEFT = 0x228EC0, SPEED_SHOWN = 0x25B2A8, WALL_HIT = 0x228F5C, WALL_SIDE = 0x228F74;
  constexpr uint32_t CAR_HIT = 0x228F80, CARS = 0x224A34, CAR_STRIDE = 0x140, CAR_VELOCITY = 0x128;
  constexpr int NCARS = 8;
}

bool CDirtFfb::Supports(const Game &game)
{
  return game.name == "dirtdvls" || game.parent == "dirtdvls";
}

void CDirtFfb::Reset(void)
{
  *this = CDirtFfb();
}

float CDirtFfb::F(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr)
{
  uint32_t u = read32(addr);
  float f;
  memcpy(&f, &u, 4);
  return std::isfinite(f) ? f : 0.0f;
}

int32_t CDirtFfb::S32(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr)
{
  return (int32_t) read32(addr);
}

unsigned CDirtFfb::U16(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr)
{
  // Big-endian: the half at addr (2-aligned)
  return (read32(addr & ~3u) >> ((addr & 2) ? 0 : 16)) & 0xFFFF;
}

CDirtFfb::Output CDirtFfb::Frame(const std::function<uint32_t(uint32_t)> &read32, int wheel, const Settings &s)
{
  Output out;
  const double t = double(m_frame++) * FRAME_MS;

  // A race: the time left running (it stands through the countdown and after the finish) and the speed shown
  // (65535 in the attract mode and the menus)
  unsigned timeLeft = U16(read32, TIME_LEFT + 2), shown = U16(read32, SPEED_SHOWN + 2);
  m_timeStill = timeLeft != m_timeLast ? 0 : std::min(m_timeStill + 1, 1000);
  m_timeLast = timeLeft;
  if (shown == 0xFFFF || m_timeStill > 120)
  {
    m_load = 1.0, m_diffSlow = 0.0, m_centre = m_slide = m_bump = 0.0;
    m_airRun = m_landArmed = 0, m_descent = 0.0, m_haveVy = false;
    m_landT0 = m_hitT0 = -1e9, m_wallPrev = m_carPrev = -1;
    return out;
  }
  out.gameScale = float(s.gameForce / 100.0);
  out.springScale = float(s.spring / 100.0);
  out.rumbleScale = float(s.gameRumble / 100.0);
  out.frictionScale = float(s.gameFriction / 100.0);

  // The car: its speed (m/s), its slide (the travel against the heading, > 0 the car going to the right of where it
  // points), its wheels' suspension
  const double vx = F(read32, VELOCITY), vz = F(read32, VELOCITY + 8);
  const double speed = std::hypot(vx, vz) * UNIT * FPS;
  const double heading = -(int16_t) (read32(HEADING) & 0xFFFF) * 2.0 * PI / 65536.0;
  double slip = 0.0;
  if (speed > 2.0)
    slip = std::remainder(std::atan2(vx, vz) - heading, 2.0 * PI);
  // The wheels' suspension: the game's -3 (hanging, fully out) to 0 (fully in), here 0 to 3, 3 fully in
  double q[4];
  for (int n = 0; n < 4; n++)
    q[n] = std::clamp(F(read32, WHEELS + WHEEL_STRIDE * n) + 3.0, 0.0, 3.0);
  // in the air: the 4 wheels hanging
  const bool air = q[0] < 0.05 && q[1] < 0.05 && q[2] < 0.05 && q[3] < 0.05;

  // The front's load: 1 driving (its suspension's median, 0.9 in), 0 with both front wheels hanging, up to 1.5
  const double load = std::clamp((q[0] + q[1]) / 2.0 / REST, 0.0, 1.5);
  m_load += (load - m_load) * 0.5;
  // stronger with the speed: a fifth standing, full from 45 km/h
  const double pace = 0.2 + 0.8 * std::clamp(speed / 12.5, 0.0, 1.0);
  // the steering as the game takes it (+-8192, the input squared, > 0 right), back to the wheel's turn
  const double steerRaw = std::clamp(S32(read32, STEERING) / 8192.0, -1.0, 1.0);
  const double steer = std::copysign(std::sqrt(std::fabs(steerRaw)), steerRaw);
  (void) wheel;

  // Centring: a spring toward the middle, 65 % at full lock (at rest, at speed), times the front's load
  const double centre = air ? 0.0 : -s.centring / 100.0 * steer * m_load * pace;
  m_centre += (centre - m_centre) * 0.5;
  // Slide: a pull toward the travel (the counter-steer), 30 % at a 90 degree slide, times the front's load
  const double slide = air ? 0.0 : s.slide / 100.0 * 0.6 * std::sin(slip) * m_load * std::clamp(speed / 8.0, 0.0, 1.0);
  m_slide += (slide - m_slide) * 0.5;
  // Bumps: the front wheels' load against each other (0 the right, 1 the left), the wheel pushed to the side pressed
  // harder (a slow part, on a slope or in a bend, and its changes, the bumps, twice as strong)
  const double diff = (q[0] - q[1]) / 2.0;
  m_diffSlow += (diff - m_diffSlow) * 0.05;
  m_bump = air ? 0.0 : std::clamp(s.bumps / 100.0 * (0.4 * diff + (diff - m_diffSlow)) * pace, -0.8, 0.8);

  // Landings: back down after 4 frames or more in the air (a jump: about a second for a big one, the car rising and
  // falling at the game's gravity, about 17 m/s/s), within 6 frames, at the first frame its vertical speed jumps up
  // by 1 m/s or more (the ground stopping the fall; at the window's end if none), above 18 km/h. A slam toward the
  // front wheel pressed in first, from half, stronger with the speed of the fall (full at 6 m/s) and the car's speed
  // (from half, full from 72 km/h)
  const double vy = F(read32, VELOCITY + 4) * UNIT * FPS;   // m/s, > 0 up
  const double vyJump = m_haveVy ? vy - m_vyPrev : 0.0;
  if (air)
  {
    m_airRun = std::min(m_airRun + 1, 1000);
    m_descent = std::max(m_descent, -vy);
  }
  else
  {
    if (m_airRun >= 4)
      m_landArmed = 6;
    m_airRun = 0;
  }
  if (m_landArmed > 0)
  {
    m_landArmed--;
    if ((vyJump >= 1.0 || m_landArmed == 0) && speed > 5.0)
    {
      m_landT0 = t + FRAME_MS, m_landArmed = 0;   // (a frame late: the picture reaches the screen after the wheel's force)
      m_landAmp = s.landing / 100.0 * std::clamp(m_descent / 6.0, 0.5, 1.0) * std::clamp(speed / 20.0, 0.5, 1.0);
      m_landSign = q[0] > q[1] + 0.2 ? 1.0 : q[1] > q[0] + 0.2 ? -1.0 : -m_landSign;
    }
    if (m_landArmed == 0)
      m_descent = 0.0;
  }
  m_vyPrev = vy, m_haveVy = true;

  // Wall hits: a new hit's countdown (30 hard, 14 light), a kick away from the wall
  const int32_t wall = S32(read32, WALL_HIT);
  if (wall >= 10 && wall > m_wallPrev + 5)
  {
    m_hitT0 = t;
    m_hitAmp = (wall >= 25 ? 1.0 : 0.5) * s.wallHit / 100.0 * std::clamp(0.4 + speed / 15.0, 0.0, 1.0);
    int32_t side = S32(read32, WALL_SIDE);
    m_hitSign = side > 0 ? 1.0 : side < 0 ? -1.0 : 0.0;
  }
  m_wallPrev = wall;

  // Car hits: a new hit's countdown (30), a kick away from the nearest rival, stronger with the speed they meet at
  const int32_t car = S32(read32, CAR_HIT);
  if (car >= 10 && car > m_carPrev + 5)
  {
    const double px = F(read32, CARS), pz = F(read32, CARS + 8);
    double best = 1e30, side = 0.0, closing = 0.0;
    for (int k = 1; k < NCARS; k++)
    {
      const uint32_t r = CARS + CAR_STRIDE * k;
      const double dx = F(read32, r) - px, dz = F(read32, r + 8) - pz, d2 = dx * dx + dz * dz;
      if (d2 < best)
      {
        best = d2;
        // the rival across the car (> 0 on its right), the speed they meet at (m/s)
        side = dx * std::cos(heading) - dz * std::sin(heading);
        const double rvx = F(read32, r + CAR_VELOCITY) - vx, rvz = F(read32, r + CAR_VELOCITY + 8) - vz;
        closing = std::hypot(rvx, rvz) * UNIT * FPS;
      }
    }
    m_hitT0 = t;
    m_hitAmp = s.carHit / 100.0 * std::clamp(0.4 + closing / 8.0, 0.0, 1.0);
    m_hitSign = side > 0.0 ? -1.0 : side < 0.0 ? 1.0 : 0.0;
  }
  m_carPrev = car;

  double v = m_centre + m_slide + m_bump;
  const double dl = t - m_landT0;
  // the landing: a slam its way for 120 ms, then a rebound, half as strong, to 200 ms
  if (dl >= 0 && dl < 200.0)
    v += m_landSign * m_landAmp * (dl < 120.0 ? 1.0 : -0.5);
  // and its thud: a 20 Hz vibration, full at once, dying out by 250 ms (felt whatever the wheel's turn)
  if (dl >= 0 && dl < 250.0)
    out.vibrate = float(std::min(1.0, m_landAmp) * (1.0 - dl / 250.0)), out.vibrateHz = 20.0f;
  const double dh = t - m_hitT0;
  if (dh >= 0 && dh < 120.0)
    v += m_hitSign * m_hitAmp * (dh < 40.0 ? 1.0 : dh < 80.0 ? -0.6 : 0.3);
  out.add = float(std::clamp(v, -1.0, 1.0));
  // In the air: the game's own force and spring gone too (the wheel limp)
  if (air)
    out.gameScale = 0.0f, out.springScale = 0.0f;

  // DIRT_FFB_LOG=1 (environment): the parts every frame of a race, on stderr
  static const bool log = getenv("DIRT_FFB_LOG") != nullptr;
  if (log)
    fprintf(stderr, "dirt %llu speed %.1f slip %+.1f steer %+.2f air %d vy %+.1f airrun %d load %.2f q %.2f %.2f %.2f %.2f | centre %+.3f slide %+.3f bump %+.3f land %+.2f hit %+.2f | add %+.3f\n",
            (unsigned long long) m_frame, speed * 3.6, slip * 180.0 / PI, steer, (int) air, vy, m_airRun, m_load, q[0], q[1], q[2], q[3],
            m_centre, m_slide, m_bump, dl >= 0 && dl < 200.0 ? m_landSign * m_landAmp : 0.0,
            dh >= 0 && dh < 120.0 ? m_hitSign * m_hitAmp : 0.0, out.add);
  return out;
}
