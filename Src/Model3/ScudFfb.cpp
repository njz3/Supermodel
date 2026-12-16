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
 * ScudFfb.cpp
 *
 * Scud Race's ENHANCED force feedback: see ScudFfb.h. Worked out in the
 * telemetry's frame (the game's world mirrored: x the other way), so that the
 * car's right is up x forward.
 */

#include "ScudFfb.h"
#include "Game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace
{
  constexpr double FPS = 57.524, FRAME_MS = 1000.0 / FPS;
  constexpr uint32_t STATE = 0x104000, CARS = 0x181100, STRIDE = 0x300;
  constexpr double PI = 3.14159265358979323846;
}

bool CScudFfb::Supports(const Game &game)
{
  return game.name == "scud" || game.name == "scudau";
}

void CScudFfb::Reset(void)
{
  *this = CScudFfb();
}

float CScudFfb::F(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr)
{
  uint32_t u = read32(addr);
  float f;
  memcpy(&f, &u, 4);
  return std::isfinite(f) ? f : 0.0f;
}

unsigned CScudFfb::B(const std::function<uint32_t(uint32_t)> &read32, uint32_t addr)
{
  // Big-endian: the byte at addr
  return (read32(addr & ~3u) >> (8 * (3 - (addr & 3)))) & 0xFF;
}

double CScudFfb::Random(void)
{
  m_rng = m_rng * 1664525u + 1013904223u;
  return (m_rng >> 8) / double(1 << 24);
}

CScudFfb::Output CScudFfb::Frame(const std::function<uint32_t(uint32_t)> &read32, int wheel, float boardForce, float gas,
                                 const Settings &s)
{
  (void) wheel;
  (void) boardForce;
  Output out;
  m_t = double(m_frame++) * FRAME_MS;
  const double t = m_t;
  // A race (not the rolling start, which the game drives)
  if (!((read32(STATE) & 0xFFFF) & 0x0400))
  {
    m_haveVy = m_inAir = false, m_fallRun = m_airFrames = 0;
    m_have = m_have2 = false, m_impPrev = 0.0f, m_contactFrames = 0, m_gearLast = 0, m_rubFree = 1000, m_rubFrames = 0, m_sideLatPrev = 0.0;
    m_pull = m_scrub = m_shove = m_rub = m_scrape = m_hum = m_gutter = m_runoff = 0.0;
    return out;
  }
  out.gameScale = float(s.gameForce / 100.0);
  out.springScale = float(s.spring / 100.0);
  out.rumbleScale = float(s.gameRumble / 100.0);

  // The car: position, heading, velocity (m/s), in the telemetry's frame
  const uint32_t c = CARS;
  double px = -F(read32, c + 0x1C), pz = F(read32, c + 0x24);
  double row2x = -F(read32, c + 0x50 + 24), row2z = F(read32, c + 0x50 + 32);
  double fx = -row2x, fz = -row2z, fl = std::sqrt(fx * fx + fz * fz);
  if (fl < 1e-3)
    return out;
  fx /= fl, fz /= fl;
  const double rx = fz, rz = -fx;   // the car's right
  double vx = -F(read32, c + 0x78) * FPS, vz = F(read32, c + 0x80) * FPS;
  double speed = std::sqrt(vx * vx + vz * vz);
  if (!m_have)
  {
    for (int i = 0; i < 4; i++)
      m_vx[i] = vx, m_vz[i] = vz;
    m_have = true;
  }
  const double k = std::min(speed / 25.0, 1.0);   // full from 90 km/h
  // The slide: the angle of the velocity to the right of the nose (degrees)
  double slip = 0.0;
  if (speed > 5.0)
  {
    double a = std::atan2(vx, vz) - std::atan2(fx, fz);
    a = std::fmod(a + 3 * PI, 2 * PI) - PI;
    slip = a * 180.0 / PI;
  }
  // (+1C4, the game's sliding flag, is set for slides one way only: the slide angle is used instead)
  const double slipAbs = std::fabs(slip);
  const bool sliding = slipAbs > 3.0 && speed > 11.0;

  // The nearest rival (its distance and which side), and the one touching the car (in its footprint: 4.5 m by
  // 2 m, the game holding cars side by side 2.1 m apart)
  double nearD = 1e9, nearLat = 0.0, touchLat = 0.0;
  bool touching = false, rubbing = false;
  for (int i = 1; i < 40; i++)
  {
    uint32_t r = c + i * STRIDE;
    double dx = -F(read32, r + 0x1C) - px, dz = F(read32, r + 0x24) - pz, d = std::sqrt(dx * dx + dz * dz);
    if (d > 8.0 && d >= nearD)
      continue;
    double lat = dx * rx + dz * rz, lon = dx * fx + dz * fz;
    if (d < nearD)
      nearD = d, nearLat = lat;
    if (std::fabs(lon) < 5.5 && std::fabs(lat) < 2.6 && (!touching || std::fabs(lat) < std::fabs(touchLat)))
    {
      touching = true, touchLat = lat;
      rubbing = rubbing || (std::fabs(lon) < 4.7 && std::fabs(lat) < 2.3);
    }
  }

  // The car's acceleration (m/s/s) and its jolt from the last frame: the game's collisions push the car, a rival's
  // too, though they leave the impact (+154) at 0
  double ax = (vx - m_vx[0]) * FPS, az = (vz - m_vz[0]) * FPS;
  double jolt = m_have2 ? std::sqrt((ax - m_ax) * (ax - m_ax) + (az - m_az) * (az - m_az)) : 0.0;
  m_ax = ax, m_az = az, m_have2 = true;

  // Drift: a pull the way the car slides, from 2 degrees, full from 15, fading out in a spin (60-90)
  {
    double a = slipAbs;
    double target = 0.0;
    if (speed > 11.0 && a > 2.0)
      target = (slip > 0 ? 1.0 : -1.0) * s.drift / 100.0 * std::clamp((a - 2.0) / 13.0, 0.0, 1.0) *
               std::clamp((90.0 - a) / 30.0, 0.0, 1.0) * std::min(speed / 30.0, 1.0);
    m_pull += (target - m_pull) * 0.3;
    // scrub: the tyres juddering while they slide, as Sega Rally 1's FFB mod (a square wave in the force, there
    // 35 Hz, here every other frame: 29 Hz; 25% of full force at 50%), from 3 degrees, full from 8, held through
    // the drift, fading out in a spin (60-90); growing with speed from 100 km/h to full at 300 (Scud's drifts are at
    // 150-300: full from 130 it was flat out too soon); with the
    // throttle: 40% lifted off, full floored (the rear tyres driven harder across the road)
    // (none in the air: m_inAir from the last frame, the jump found below)
    m_gas += (std::clamp((double) gas, 0.0, 1.0) - m_gas) * 0.35;
    double scrub = sliding && !m_inAir ? s.scrub / 100.0 * 0.5 * std::clamp((a - 3.0) / 5.0, 0.0, 1.0) *
                             std::clamp((90.0 - a) / 30.0, 0.0, 1.0) * std::clamp((speed * 3.6 - 100.0) / 200.0, 0.0, 1.0) *
                             (0.4 + 0.6 * m_gas) : 0.0;
    m_scrub += (scrub - m_scrub) * 0.15;
    if (m_scrub < 0.002 && scrub == 0.0)
      m_scrub = 0.0;
  }

  // Hits: the impact rising (a hit; 4400 the hard ones), held (in contact: a wall's scrape)
  {
    float imp = F(read32, c + 0x154);
    bool hit = imp > 0.0f && (m_impPrev <= 0.0f || imp > m_impPrev + 1.0f);
    if (imp > 0.0f && imp >= m_impPrev)
      m_contactFrames++;
    else if (imp <= 0.0f)
      m_contactFrames = 0;
    // a rival's knock: a jolt with a rival touching (hits from behind or ahead); or a rival coming against the car's
    // side, which the game eases apart with no jolt: its closing speed across (m/s) the thud's strength
    bool carKnock = rubbing && jolt > 50.0 && speed > 5.0;
    // (leaning on a rival, the game pushes the two apart again and again: those knocks lighter and no closer than 0.5 s)
    const bool leaning = m_rubFrames > 20;
    if (carKnock && leaning && t - m_hitT0 < 500)
      carKnock = false;
    double closing = m_sideLatPrev > 0.0 ? (m_sideLatPrev - std::fabs(touchLat)) * FPS : 0.0;
    bool sideHit = rubbing && std::fabs(touchLat) > 1.0 && m_rubFree >= 20 && closing > 0.3 && speed > 5.0;
    if ((hit || carKnock || sideHit) && t - m_hitT0 > 250)
    {
      // (a car's when a rival is against the car, in its footprint; else a wall's)
      bool car = carKnock || sideHit || touching;
      if (car)
        nearLat = touchLat;
      // the way the car was knocked: its velocity across, over the last frames; else away from the rival
      double dvx = vx - m_vx[3], dvz = vz - m_vz[3];
      double across = dvx * rx + dvz * rz;
      double sign = sideHit || (carKnock && leaning) ? (touchLat > 0 ? -1.0 : 1.0)   // (away from the rival: the front pushed aside)
                  : std::fabs(across) > 0.3 ? (across > 0 ? 1.0 : -1.0) : car ? (nearLat > 0 ? -1.0 : 1.0) : (m_pull >= 0 ? 1.0 : -1.0);
      double strength = hit ? (imp >= 4000.0f ? 1.0 : 0.75)
                      : carKnock ? std::clamp(jolt / 150.0, 0.5, 1.0) * (leaning ? 0.5 : 1.0) : std::clamp(0.6 + closing / 5.0, 0.6, 1.0);
      double amp = (car ? s.carHit : s.wallHit) / 100.0 * strength * std::clamp(0.5 + speed / 60.0, 0.5, 1.0);
      m_hitT0 = t, m_hitSign = sign, m_hitAmp = amp, m_wall = !car;
      m_hitKind = hit ? (car ? 'c' : 'w') : sideHit ? 's' : leaning ? 'l' : 'k';
      if (!car)
        m_wallSign = sign;
    }
    // the scrape: in contact with a wall a few frames on, the faster the stronger
    double target = m_wall && imp > 0.0f && m_contactFrames > 4 && !touching ? s.wallScrape / 100.0 * k : 0.0;
    m_scrape += (target - m_scrape) * (target > m_scrape ? 0.5 : 0.25);
    m_impPrev = imp;
    m_rubFree = rubbing ? 0 : m_rubFree + 1;
    m_rubFrames = rubbing ? m_rubFrames + 1 : 0;
    m_sideLatPrev = touching ? std::fabs(touchLat) : nearD < 8.0 ? std::fabs(nearLat) : 0.0;
  }
  for (int i = 3; i > 0; i--)
    m_vx[i] = m_vx[i - 1], m_vz[i] = m_vz[i - 1];
  m_vx[0] = vx, m_vz[0] = vz;

  // Shove: a rival rubbing alongside pulls the wheel away from it; rub: and rumbles it (each its own strength, 0 off)
  {
    double target = rubbing && speed > 5.0 ? (touchLat > 0 ? -1.0 : 1.0) * s.carShove / 100.0 : 0.0;
    m_shove += (target - m_shove) * 0.35;
    double rub = rubbing && speed > 5.0 ? s.carRub / 100.0 * 0.5 : 0.0;
    m_rub += (rub - m_rub) * 0.35;
  }

  // Landings: in the air the car falls at exactly gravity, frame after frame (the game glues it to the road
  // otherwise); a jump (6 frames of it on, the game's pulls down a slope in it included) lands when the ground first
  // slows the fall. Beginner's drop into the tunnel: 0.6-0.8 s of air at 250-290 km/h
  {
    const double vy = F(read32, c + 0x7C), g = 9.81 / (FPS * FPS);   // m a frame, and gravity's change of it
    const double dvy = vy - m_vyPrev;
    if (m_haveVy)
    {
      bool falling = std::fabs(dvy + g) < 0.0009 && vy < -0.02;
      m_fallRun = falling ? m_fallRun + 1 : 0;
      if (m_fallRun >= 6 && !m_inAir)
        m_inAir = true, m_airFrames = m_fallRun;
      else if (m_inAir)
      {
        m_airFrames++;
        if (!falling && dvy > -g + 0.0009)
        {
          // landed: a thump, the longer the jump the harder
          if (s.landing)
            m_landT0 = t, m_landAmp = s.landing / 100.0 * std::clamp(m_airFrames / 35.0, 0.3, 1.0) * std::clamp(0.5 + speed / 60.0, 0.5, 1.0);
          m_inAir = false, m_airFrames = 0;
        }
        else if (m_airFrames > 300)
          m_inAir = false, m_airFrames = 0;   // (not a jump: falling that long)
      }
    }
    m_vyPrev = vy, m_haveVy = true;
  }

  // Gear changes: a push and back over 100 ms (up for a higher gear)
  {
    uint32_t g = read32(c + 0x13C);
    if (g != m_gearLast)
    {
      if (m_gearLast >= 1 && m_gearLast <= 4 && g >= 1 && g <= 4 && t - m_gearT0 > 150 && s.gear)
        m_gearSign = g > m_gearLast ? 1.0 : -1.0, m_gearAmp = s.gear / 100.0 * (g > m_gearLast ? 1.0 : 0.8), m_gearT0 = t;
      m_gearLast = g;
    }
  }

  // Surfaces under the wheels: grass hums, the gutter rumbles, the run-off buzzes
  {
    int grass = 0, gutter = 0, runoff = 0;
    for (uint32_t o : { 0x18Eu, 0x192u, 0x196u, 0x19Au })
    {
      unsigned id = B(read32, c + o);
      grass += id == 3, gutter += id == 4 || id == 5 || id == 9, runoff += id == 6;
    }
    m_hum += (s.grass / 100.0 * grass / 4.0 * k - m_hum) * 0.3;
    m_gutter += (s.gutter / 100.0 * gutter / 4.0 * k - m_gutter) * 0.4;
    m_runoff += (s.runoff / 100.0 * runoff / 4.0 * k - m_runoff) * 0.3;
    if ((m_frame & 3) == 0)
      m_humHz = Random() < 0.6 ? 23.0 : 37.0;
  }

  // The mix
  double v = m_pull + m_shove;
  bool odd = (m_frame & 1) != 0;
  if (m_rub > 0.002)
    v += (odd ? 1 : -1) * m_rub * (0.5 + 0.5 * Random());
  double dl = t - m_hitT0;
  if (dl >= 0 && dl < 120.0)
  {
    v += m_hitSign * m_hitAmp * (dl < 60.0 ? 1.0 : dl < 90.0 ? -0.6 : 0.3);
    out.gameScale *= 0.3f;   // the thud through clean
  }
  // the landing: a shudder over 100 ms, the game's torque let through lightly
  double dland = t - m_landT0;
  if (dland >= 0 && dland < 105.0)
  {
    const double env = dland < 35.0 ? 1.0 : dland < 70.0 ? 0.6 : 0.3;
    v += (odd ? 1 : -1) * m_landAmp * env;
    out.gameScale = std::min(out.gameScale, float(s.gameForce / 100.0 * 0.3));
  }
  double dg = t - m_gearT0;
  if (dg >= 0 && dg < 100.0)
    v += m_gearSign * m_gearAmp * (dg < 50.0 ? 1.0 : -0.6);
  if (m_scrape > 0.001)
    v += m_wallSign * m_scrape * 0.35 + (odd ? 1 : -1) * m_scrape * (0.6 + 0.4 * Random());
  if (m_gutter > 0.001)
    v += (odd ? 1 : -1) * m_gutter * 0.6 * (0.6 + 0.4 * Random());
  // the wheel's vibration: the strongest texture, at its frequency
  struct { double amp, hz; } tex[3] = { { m_hum, m_humHz }, { m_gutter, 18.0 }, { m_runoff, 35.0 + 6.0 * (Random() - 0.5) } };
  for (const auto &x : tex)
    if (x.amp > out.vibrate)
      out.vibrate = float(std::min(x.amp, 1.0)), out.vibrateHz = float(x.hz);
  out.add = float(v);
  out.judder = float((odd ? 1 : -1) * std::min(m_scrub, 0.5));

  // SCUD_FFB_LOG=1 (environment): the parts every frame of a race, on stderr
  static const bool log = getenv("SCUD_FFB_LOG") != nullptr;
  if (log)
    fprintf(stderr, "scud %llu speed %.0f slip %+.1f sliding %d near %.1f imp %.0f | add %+.3f scale %.2f vib %.2f %.0fHz | pull %+.2f scrub %.2f shove %+.2f scrape %.2f hum %.2f gutter %.2f runoff %.2f hit %+.2f %c land %.2f air %d\n",
            (unsigned long long) m_frame, speed * 3.6, slip, (int) sliding + 2 * (int) rubbing, nearD, (double) m_impPrev, out.add, out.gameScale,
            out.vibrate, out.vibrateHz, m_pull, m_scrub, m_shove, m_scrape, m_hum, m_gutter, m_runoff,
            dl >= 0 && dl < 120.0 ? m_hitSign * m_hitAmp : 0.0, m_hitKind,
            dland >= 0 && dland < 105.0 ? m_landAmp : 0.0, m_inAir ? m_airFrames : 0);
  return out;
}
