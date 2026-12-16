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
 * Srally2Ffb.h
 *
 * Sega Rally 2's ENHANCED force feedback (the FFBEnhanced setting), ported
 * from the Sega Rally 2 native PC port's FFB MODE ENHANCED
 * (snicolast/SegaRally2Native, src/runtime/ffb_model.cpp): during a race, the
 * wheel's force worked out from the player's car in the game's RAM instead of
 * the drive board's torque. The model (FfbModel) is the port's, unchanged; the
 * game's RAM is read through the main board's bus, the game's collision sounds
 * from the MIDI bytes it sends the sound board. One change from the port: in
 * the air the wheel goes light as a feather (the surfaces, the bumps, the low
 * speed centring and the damper fade with the front wheels' load, as the self
 * aligning already did); the landing's thump and the hits stay.
 *
 * In the port, ENHANCED force feedback (OPTIONS > WHEEL > FFB MODE): the wheel's force
 * worked out from the player's car in the game's RAM, in the spirit of the
 * Model 2 Sega Rally's drive board, instead of the Sega Rally 2 board's few
 * effects (a constant force, a sine, the centring).
 *
 * What it is made of (ffb_model.cpp has the details):
 *   self aligning  the front tyres pull the wheel to where the front axle is
 *                  really going: heavy in a bend, light as the front lets go
 *                  (understeer, in the air), and in a slide it turns the
 *                  wheel into the counter-steer by itself
 *   cornering      the weight of the bend, from the path's curvature
 *   surfaces       each wheel's own ground (asphalt, gravel, mud, snow, the
 *                  bridge's planks): grip, texture, and a tug towards the
 *                  side whose wheels drag more
 *   wheels         the front wheels' speed against the car's: locking under
 *                  braking (light, juddering), wheelspin (squirm)
 *   bumps          the body's roll and pitch jolts, kicked to their side
 *   impacts        walls, cars, rocks and landings: a kick to the side the
 *                  car was hit from, and a rattle
 *   centring       a spring at low speed, where there is no self aligning
 *   ENHANCED PLUS  all of the above and, from each wheel's suspension and ground: the
 *                  pull of a side slope, the steering heavier into a dip and lighter over
 *                  a crest, and a bump under one front wheel kicking the wheel to its side
 */

#ifndef INCLUDED_SRALLY2FFB_H
#define INCLUDED_SRALLY2FFB_H

#include <cstdint>

class IBus;
struct Game;

// The strengths, 0..1 (the FFBEnhanced... settings); ForceFeedbackGain is applied after, by the input system
struct FfbTuning {
    float sat = 0.7f;      // SELF ALIGNING (and the cornering weight)
    float road = 0.5f;     // ROAD FEEL: surfaces, bumps, the wheels
    float impacts = 0.7f;  // IMPACTS
    float centre = 0.25f;  // the low speed centring (CENTRING SPRING)
    // Frames a car hit waits before it is felt: the picture shows a game frame some frames after
    // it is worked out (interpolation, the swap chain, the monitor), and the wheel does not
    int contact_delay = 4;
    // ENHANCED PLUS: ENHANCED and its per-wheel parts (the side slope's pull, the front's load,
    // a bump under one front wheel), from the suspension and the ground under each wheel
    bool plus = false;
    // ENHANCED PLUS's strengths, 0..1 (0.5: as written below): the side slope, the front's load, the kicks,
    // the tarmac slide's judder
    float plus_slope = 0.5f, plus_load = 0.5f, plus_kicks = 0.5f, plus_slide = 0.5f;
};

// One game frame of the player's car, as the game's RAM has it
struct FfbCar {
    bool racing = false;
    float vx = 0, vz = 0;       // world velocity, m/s (x, z; y is up)
    float y = 0;                // height, m
    float heading = 0;          // rad: minus the yaw word (+0x1A)
    float pitch = 0, roll = 0;  // rad
    float wheel[4] = {};        // wheel speeds, m/s (0, 1 the front)
    uint16_t ground = 0;        // a nibble a wheel (0, 1 the front): the ground type
    uint32_t section = 0;       // track section (the bridge)
    // Per wheel (0 front left, 1 front right, 2 rear left, 3 rear right), for ENHANCED PLUS: its
    // suspension's compression (m, about 0.125 at rest, more as it is loaded) and the ground's height under it (m)
    float susp[4] = {}, ground_y[4] = {};
    bool in_air = false;
    float steer = 0;            // the wheel as the game reads it, -1 (left) .. 1 (right)
    float brake = 0, gas = 0;   // 0..1
    // Another car that has just come inside the player's car (CSrally2Ffb::Frame): its closing
    // speed, m/s (0 none), and its side (+1 the right, -1 the left)
    float contact = 0, contact_side = 0;
    bool contact_pushed = false;   // (CSrally2Ffb::Frame: the tracker saw the two pushed apart)
    bool wall_sound = false;   // the game played a hit on a wall or the scenery this frame
    // The game's own wall contact this frame (fn_0002F378): the push the road's edges give the car's
    // corners, m (world x / z; 0 none): scrapes and taps included, which neither slow the car nor play a sound
    float wall_px = 0, wall_pz = 0;
};

struct FfbOut {
    float force = 0;   // -1..1, + pushes the wheel to the right
    float shake = 0;   // 0..1 (wheels without a constant force get it as rumble)
    float load = 1;    // (Supermodel) the front wheels' load, 0 in the air: the wheel's damper goes with it
};

class FfbModel {
public:
    void reset() { *this = FfbModel{}; }
    FfbOut step(const FfbCar& car, const FfbTuning& t);

    // The parts of the last step, for SR2_FFB_LOG and the tests
    struct Parts {
        float speed = 0, beta = 0, yaw_rate = 0, alpha_front = 0, lat_g = 0;
        float sat = 0, corner = 0, centre = 0, surface = 0, drag = 0, bump = 0, wheels = 0, impact = 0;
        float lock = 0, spin = 0, dv6 = 0, slow = 0, hit = 0, wall = 0;
        float camber = 0, front_load = 1, kick = 0, land = 0, slide = 0;   // (ENHANCED PLUS)
    } parts;

private:
    bool have_ = false;
    int frames_ = 0;
    float heading_ = 0, path_ = 0, y_ = 0, vy_ = 0, pitch_rate_ = 0, roll_rate_ = 0;
    float pitch_ = 0, roll_ = 0;
    float yaw_rate_ = 0, path_rate_ = 0;      // rad/s, smoothed
    float hvx_[8] = {}, hvz_[8] = {};         // the last frames' velocity, for the impacts
    float hsp_[16] = {};                      // and speed, for the crashes that slow the car
    float hr_[8] = {};                        // and yaw rate, for the side of a crash
    float sat_ = 0;                           // the smoothed aligning part
    float load_ = 0;                          // the front's load: 0 in the air, back to 1 on the ground
    // A hit's pull: towards target over a few frames, held, then let go; its side for the scrape
    float impact_ = 0, impact_target_ = 0, impact_side_ = 0;
    int impact_hold_ = 0, jolt_frames_ = 0;   // jolt: the first frames of a hit, sharper
    float rattle_ = 0, scrape_ = 0, thump_ = 0, last_hit_ = 0, bump_ = 0;
    float wander_ = 0, wander_to_ = 0, phase_ = 0;   // the surface's two layers
    int air_ = 0, plank_ = 0, cool_ = 0, landed_ = -1;   // landed_: frames since a landing (-1 none)
    int brake_off_ = 0;                                  // frames since the brake was let go
    int wall_ago_ = 1000;                                // frames since the game's wall hit sound
    int wall_free_ = 1000;                               // frames since the game last pushed the car off a wall
    uint32_t seed_ = 12345;
    // ENHANCED PLUS: the side slope's pull (smoothed), the front suspension's last second, the last frame's suspension
    bool plus_have_ = false;
    float camber_ = 0, susp_avg_ = 0, susp_[4] = {};
    float nose_ = 0;   // a landing: how much the front wheels came down ahead of the rear ones
    float slide_ = 0;  // the tarmac slide's judder, its strength (smoothed)
    float slide_gas_ = 0;  // the accelerator for it, 0..1 (smoothed)
};


// The model run on the game's RAM, once a frame (CModel3::RunFrame, once the
// main board and the drive board have run theirs)
class CSrally2Ffb
{
public:
  // The ROM set the RAM addresses were checked on: srally2 (export)
  static bool Supports(const Game &game);

  // Each byte the game writes to the sound board's MIDI port: its collision
  // sounds (A0 14 kind: 04 another car, 00-03 the walls and the scenery, 08 a
  // scrape) tell the model a hit is real
  void MidiByte(uint8_t data);

  // The frame: false outside a race (the drive board's force is played then).
  // steer: the wheel as the game reads it (0-255, 0x80 the centre, more to the
  // right), gas and brake 0-255
  bool Frame(IBus &bus, const FfbTuning &t, unsigned steer, unsigned gas, unsigned brake, FfbOut &out);

  // A state loaded: the car's history starts again
  void Reset(void);

private:
  FfbModel m_model;
  int m_sounds = 0;              // the collision sounds since the last frame: 1 another car, 2 a wall or the scenery
  uint8_t m_msg[3] = {};         // the MIDI command being received
  int m_msgLength = 3;
  bool m_fresh = true;           // a new race: the trackers start again
  bool m_freshDelay = true;
  unsigned long long m_frame = 0;
  // The cars near the player's, followed frame by frame (another car's hit)
  struct Near
  {
    uint32_t car = 0;
    float closing = 0;   // last frame's, m/s (+ coming together)
    int cool = 0;        // frames before it can hit again
    bool inside = false; // inside the contact box
  };
  Near m_near[16];
  struct Candidate
  {
    float contact = 0, side = 0;
    int age = -1;   // -1 none
  };
  Candidate m_cand;
  int m_contactCool = 0;          // frames before another car contact can be felt
  float m_pairX = 0, m_pairZ = 0; // the game's car push pair (0x22F3B8 / 0x22F3BC) last frame
  struct Pending
  {
    float contact, side;
    int at;
  };
  Pending m_pending[8] = {};
  int m_nPending = 0;
  int m_delayFrame = 0;
};

#endif  // INCLUDED_SRALLY2FFB_H
