/**
 ** Supermodel
 ** A Sega Model Series Arcade Emulator.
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
 * Model2Comm.cpp
 *
 * The Model 2 communication board: MAME's m2comm (M2COMM_SIMULATION), its
 * sockets replaced by CNetBoardLink, or by a loopback when not networked.
 *
 * Based on original work by Ariane Fugmann in MAME. Portions Copyright (c)
 * Ariane Fugmann, used under the BSD 3-Clause License: see Docs/README.txt.
 */

#include "Model2/Model2Comm.h"
#include "Model3/NetBoardLink.h"
#include "BlockFile.h"
#include "OSD/Logger.h"
#include "OSD/Thread.h"
#include <algorithm>
#include <chrono>
#include <climits>
#include <cstring>
#include <map>
#include <thread>

// The init command's link timer (58 fps * 4 s), and what a slave leaves of it
// before it asks a running ring for a new link: its game must set the role first
static constexpr uint16_t LINK_TIMER = 0xe8;
static constexpr uint16_t ASK_TIMER = LINK_TIMER - 16;
// A linked board without data from the others for so long (vblanks) goes on alone, and then sends so often. Longer than
// the link timer: the others wait for a master whose game starts its board again (Sega Rally's, when a slave comes back)
static constexpr unsigned SILENCE_TICKS = 10 * 58;
static constexpr unsigned ALONE_SEND_TICKS = 29;
// The master's link frames sent again if they have not come round (vblanks)
static constexpr unsigned RELINK_TICKS = 2 * 58;
// The flips of the gate before the link: with the lines closed, and a slave's in all (as many as the master's link
// timer takes: started together, the slave sees what it does in MAME)
static constexpr unsigned CLOSED_FLIPS = 8;
static constexpr unsigned SLAVE_FLIPS = LINK_TIMER;

// The start of these games waits for the others to reach each step of it, told
// by these bits of their data. A game that has started never goes through them
// again, and a machine started again alone would wait for ever: for a time
// after its link (vblanks, 22 s) it sees its own step in the others' data.
// Then bits that are set in a race, for the games whose race does not go on when
// a machine is linked again (see MayRelink()). Last, the games that cannot be
// played on a slave without its master: they wait for ever (see Relink())
static const std::map<std::string, CModel2Comm::GameState> GAME_STATES =
{
  { "daytona",  { 0x00, 0x00, 0x1b, 0xff, false, 0x16, 0x2f } },   // the game's state
  { "indy500",  { 0x10, 0x0f, 0x19, 0x01, true } },
  { "manxtt",   { 0x04, 0xff, 0x00, 0x00, true } },
  { "motoraid", { 0x12, 0x0f, 0x00, 0x00, true } },   // the other bits: the cabinet's number
  { "overrev",  { 0x00, 0x00, 0x0c, 0xff } },
  { "sgt24h",   { 0x02, 0xff, 0x00, 0x00, true } },
  { "srallyc",  { 0x00, 0x00, 0x00, 0x00, true } },
  { "stcc",     { 0x05, 0xff } },
  { "von",      { 0x00, 0x00, 0x00, 0x00, true } },
};
static constexpr unsigned LATE_TICKS = 22 * 58;
// Such a game's own block (up to the frame offset) keeps still while it waits:
// for this long (vblanks, 30 s: longer than a CONTINUE screen), it waits for a
// machine that has left. Some counters run on then: one byte in Indy 500, four in
// Virtual On. (Over Rev's race alone changes as little)
static constexpr unsigned STILL_TICKS = 30 * 58;
static constexpr int      STILL_BYTES = 4;

CModel2Comm::CModel2Comm() :
    m_shared{},
    m_buffer0{}
{
}

CModel2Comm::~CModel2Comm()
{
  m_quit = true;
  if (m_link)
    m_link->Cancel();
  if (m_connectThread.joinable())
    m_connectThread.join();
}

void CModel2Comm::Init(std::shared_ptr<CNetServer> server, const std::string &address, uint16_t port, bool frameSync, const std::string &game)
{
  m_frameSync = frameSync;
  auto it = GAME_STATES.find(game);
  if (it != GAME_STATES.end())
    m_gameState = it->second;
  if (server)
  {
    m_link = std::make_unique<CNetBoardLink>(server, LinkTypes::Model2Comm, address, port);
    m_connectThread = std::thread(&CModel2Comm::ConnectProc, this);
  }
}

// As CSimNetBoard: the output connection, then the previous machine's. The next
// machine may close the output connection (it came before that machine could
// answer, or that machine restarted): it is opened again. So are both, for as
// long as the game runs, when a machine leaves the ring
void CModel2Comm::ConnectProc()
{
  Thread::SetCurrentName("Model2CommConnect");
  while (!m_quit)
  {
    if (m_link->Connected())
    {
      if (!m_connected)
        InfoLog("Model 2 communication board: connected.");
      m_connected = true;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    else
    {
      m_connected = false;
      // Nothing to do while the output connection is open. The next machine
      // closes it if our join reaches it before its own link exists (its
      // server starts first): connect again
      m_link->Connect();
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }
}

// MAME: both sockets are open (always, linked to itself)
bool CModel2Comm::LinesOpen() const
{
  return !m_link || m_connected;
}

void CModel2Comm::Reset()
{
  // MAME's device_reset
  m_zfg = 0;
  m_cn = 0;
  m_fg = 0;
  m_linkEnable = 0;
  m_linkAlive = 0;
  m_linkTimer = 0;
  m_zfgDelay = 0;
  m_relinking = false;
  m_alone = false;
  m_loopback.clear();
}

void CModel2Comm::WriteCN(uint8_t data)
{
  m_cn = data & 1;
  if (!m_cn)
  {
    // reset command
    m_linkEnable = 0;
    m_zfg = 0;
    m_cn = 0;
    m_fg = 0;
  }
  else
  {
    // init command
    m_linkEnable = 1;
    m_linkID = 0;
    m_linkAlive = 0;
    m_linkCount = 0;
    m_linkTimer = LINK_TIMER;
    m_flips = 0;
    m_lateTicks = 0;
    m_playing = false;
    m_stillTicks = 0;
    m_relinking = false;
    m_alone = false;
    m_silence = 0;
    memset(m_shared, 0, sizeof(m_shared));
    m_shared[0x01] = 0x02;
    // frame size 0E00
    m_shared[0x12] = 0x00;
    m_shared[0x13] = 0x0e;
    // frame offset
    m_shared[0x14] = m_frameOffset & 0xff;
    m_shared[0x15] = m_frameOffset >> 8;
    Tick();
  }
}

uint8_t CModel2Comm::ReadFG()
{
  ReadFGLink();
  return (m_fg | (~m_zfg << 7) | 0x7e) & 0xff;
}

void CModel2Comm::Tick()
{
  if (m_linkEnable != 1)
    return;

  int frameStart = 0x2000;
  int frameSize = std::min((m_shared[0x13] << 8) | m_shared[0x12], 0x1000);
  int frameOffset = (frameStart | (m_shared[0x15] << 8) | m_shared[0x14]) & 0x3fff;
  int dataSize = frameSize + 1;
  int recv = 0;
  int idx = 0;

  // EPR-16726 uses fg for master/slave; EPR-18643(A) checks shared[1], with a fallback to fg
  bool isMaster = m_fg == 1 || m_shared[1] == 1;
  bool isSlave = m_fg == 0 && m_shared[1] == 2;
  bool isRelay = m_fg == 0 && m_shared[1] == 0;

  if (m_linkAlive == 2)
  {
    // link failed
    m_shared[0] = 0xff;
    return;
  }
  else if (m_linkAlive == 0)
  {
    // link not yet established
    m_shared[0] = 0x00;
    m_shared[2] = 0xff;
    m_shared[3] = 0xff;

    // The game counts its time by the flip gate. Daytona USA's slave needs the
    // link within 335 flips, and the master's takes 453 frames from its start:
    // the time stands still after some flips, until the lines are open, and a
    // slave's until the link, so that it can start long before the master. It
    // cannot stand still from the start: Sega Touring Car and Over Rev wait for
    // a flip before they choose their role, and Indy 500's slave for more
    unsigned flips = !LinesOpen() ? CLOSED_FLIPS : !m_link || isMaster ? UINT_MAX : SLAVE_FLIPS;
    if (m_flips < flips)
    {
      m_flips++;
      m_zfg ^= 1;
    }

    if (LinesOpen())
    {
      recv = ReadFrame(dataSize);
      while (recv > 0)
      {
        idx = m_buffer0[0];
        if (idx == 0xff)
        {
          // FF: link id
          if (isMaster)
          {
            // the master gets the first id and starts the next state
            m_linkID = 1;
            m_linkCount = m_buffer0[1];
            m_lateTicks = m_buffer0[3] ? LATE_TICKS : 0;
            m_linkTimer = 0;
          }
          else
          {
            // a slave takes its own id, a relay does nothing
            if (isSlave)
              m_buffer0[1]++;
            SendFrame(dataSize);
          }
        }
        else if (idx == 0xfe)
        {
          // FE: link size
          m_lateTicks = m_buffer0[3] ? LATE_TICKS : 0;
          if (isSlave)
          {
            m_linkID = m_buffer0[1];
            m_linkCount = m_buffer0[2];
            m_buffer0[1]--;
            SendFrame(dataSize);
          }
          else if (isRelay)
          {
            m_linkID = 0;
            m_linkCount = m_buffer0[2];
            SendFrame(dataSize);
          }
          InfoLog("Model 2 communication board: link established, id %d of %d.", m_linkID, m_linkCount);
          m_linkAlive = 1;
          m_shared[0] = 0x01;
          m_shared[2] = m_linkID;
          m_shared[3] = m_linkCount;
        }
        else if (idx == 0xfc && !isMaster)
        {
          // FC: the ring runs without this board, which was started again: it
          // passes the vsync on, marked: 2 first, then 0 for the master to link
          // the ring again
          if (m_linkTimer <= ASK_TIMER)
            m_buffer0[1] = 0x00;
          else if (m_buffer0[1] != 0x00)
            m_buffer0[1] = 0x02;
          SendFrame(dataSize);
        }

        recv = m_linkAlive == 0 ? ReadFrame(dataSize) : 0;
      }

      // the master, link not yet established
      if (isMaster && m_linkAlive == 0)
      {
        if (m_linkTimer == 1)
        {
          // first packet
          m_buffer0[0] = 0xff;
          m_buffer0[1] = 0x01;
          m_buffer0[2] = 0x00;
          m_buffer0[3] = 0x00;
          SendFrame(dataSize);
        }
        else if (m_linkTimer == 0)
        {
          // second packet
          m_buffer0[0] = 0xfe;
          m_buffer0[1] = m_linkCount;
          m_buffer0[2] = m_linkCount;
          m_buffer0[3] = m_lateTicks > 0;
          SendFrame(dataSize);
          InfoLog("Model 2 communication board: link established, id %d of %d.", m_linkID, m_linkCount);
          m_linkAlive = 1;
          m_shared[0] = 0x01;
          m_shared[2] = m_linkID;
          m_shared[3] = m_linkCount;
        }
        else if (m_linkTimer > 1)
          m_linkTimer--;
      }
      else if (m_linkAlive == 0 && m_linkTimer > ASK_TIMER)
        m_linkTimer--;
    }
  }

  // link established
  if (m_linkAlive == 1)
  {
    m_relinkTicks++;
    if (m_lateTicks > 0)
      m_lateTicks--;

    int play = m_shared[0x2000 + m_gameState.playOffset] & m_gameState.playMask;
    if (m_gameState.playValue)
    {
      // Daytona USA's race with other cars, begun when their machines had left,
      // stands at its rolling start until they are back: not under way
      uint8_t cars = m_shared[0x2000 + m_gameState.carsOffset];
      m_playing = play == m_gameState.playValue && (m_playing || !m_alone || (cars & (cars - 1)) == 0);
    }
    else
      m_playing = play != 0;
    int ownSize = frameOffset > frameStart && frameOffset - frameStart < frameSize ? frameOffset - frameStart : frameSize;
    int changed = 0;
    for (int j = 0; j < ownSize && changed <= STILL_BYTES; j++)
      changed += m_lastData[j] != m_shared[frameStart + j];
    m_stillTicks = changed <= STILL_BYTES ? m_stillTicks + 1 : 0;
    memcpy(m_lastData, m_shared + frameStart, frameSize);
    m_roundRead = false;
    ReadRing();

    // a machine has left: this one's game goes on without it (it would wait for
    // ever for the flip gate, which the other machines' data turns)
    if (m_link && !m_alone && (!m_connected || ++m_silence > SILENCE_TICKS))
      GoAlone();
    if (m_alone)
    {
      // a ring of one machine: its own data comes back. Daytona USA's slave
      // stops during a race if the master's data stands still
      memcpy(m_buffer0, m_shared + frameStart, frameSize);
      for (int j = 0; j < frameSize; j++)
        m_shared[(frameOffset + j) & 0x3fff] = m_buffer0[j];
      m_shared[3] = 1;
      m_zfg ^= 1;
      if (++m_aloneTicks % ALONE_SEND_TICKS == 0)
      {
        // the master's vsync, which comes back if the ring is whole again; the
        // others, an empty frame (the connection breaks if nobody is there)
        if (isMaster)
        {
          m_buffer0[0] = 0xfc;
          m_buffer0[1] = 0x01;
          SendFrame(dataSize);
        }
        else if (m_connected)
          m_link->Send(nullptr, 0);
      }
      m_zfgDelay = 2;
      return;
    }

    // wait for the vsync (MAME's -comm_framesync)
    m_linkTimer = m_frameSync ? 1 : 0;

    if (isMaster)
    {
      // the ring buffer
      SendData(m_linkID, frameStart, frameSize, dataSize);
      // vsync
      m_buffer0[0] = 0xfc;
      m_buffer0[1] = 0x01;
      SendFrame(dataSize);
    }

    m_zfgDelay = 2;
  }
}

// MAME's read_fg: frames that arrived since the vblank
void CModel2Comm::ReadFGLink()
{
  if (m_zfgDelay > 0)
  {
    m_zfgDelay--;
    return;
  }
  if (m_linkAlive == 1)
    ReadRing();
}

// The linked ring's frames that have arrived, one round (data and vsync) for a
// vblank (frame sync: up to the vsync). Indy 500 counts the other machine's
// frames: none for a vblank, then two for the next, are errors, and after some
// thirty of them it links again. One more round may wait for the next vblank
void CModel2Comm::ReadRing()
{
  if (m_roundRead)
    return;
  bool data = false;
  int frameStart = 0x2000;
  int frameSize = std::min((m_shared[0x13] << 8) | m_shared[0x12], 0x1000);
  int frameOffset = (frameStart | (m_shared[0x15] << 8) | m_shared[0x14]) & 0x3fff;
  int dataSize = frameSize + 1;

  bool isMaster = m_fg == 1 || m_shared[1] == 1;
  bool isSlave = m_fg == 0 && m_shared[1] == 2;
  bool isRelay = m_fg == 0 && m_shared[1] == 0;

  do
  {
    // waiting for the vsync (frame sync): the read waits
    int recv = ReadFrame(dataSize, m_linkTimer == 1);
    while (recv > 0)
    {
      int idx = m_buffer0[0];
      if (idx <= m_linkCount)
      {
        // into the ring buffer
        for (int j = 0; j < frameSize; j++)
          m_shared[(frameOffset + j) & 0x3fff] = m_buffer0[1 + j];
        // a late board's game: the others are where it is
        if (m_lateTicks > 0 && m_gameState.mask)
        {
          uint8_t &state = m_shared[(frameOffset + m_gameState.offset) & 0x3fff];
          state = (state & ~m_gameState.mask) | (m_shared[0x2000 + m_gameState.offset] & m_gameState.mask);
        }
        m_zfg ^= 1;
        data = true;
        m_silence = 0;
        Rejoin();
        if (isSlave)
          SendData(m_linkID, frameStart, frameSize, dataSize);
        else if (isRelay)
          SendFrame(dataSize);
      }
      else if (idx == 0xfc)
      {
        // FC: vsync
        m_linkTimer = 0;
        if (!isMaster)
          SendFrame(dataSize);
        else if (m_buffer0[1] == 0x00)
          AskRelink(dataSize);
        else if (m_buffer0[1] == 0x01)
          Rejoin();   // it went round linked boards only
        if (data && RoundsWaiting() <= 1)
        {
          m_roundRead = true;
          break;
        }
      }
      else
        Relink(isMaster, isSlave, dataSize);
      recv = ReadFrame(dataSize);
    }
  } while (m_linkTimer == 1 && m_linkAlive == 1);
}

// The ring is cut: the game runs on, alone in the ring, until the ring is whole
// again
void CModel2Comm::GoAlone()
{
  if (m_alone)
    return;
  InfoLog("Model 2 communication board: a machine has left the link, this one goes on alone until it is back.");
  m_alone = true;
  m_aloneTicks = 0;
  m_relinking = false;
  m_linkTimer = 0;
}

void CModel2Comm::Rejoin()
{
  if (!m_alone)
    return;
  InfoLog("Model 2 communication board: the link is back, id %d of %d.", m_linkID, m_linkCount);
  m_alone = false;
  m_silence = 0;
  m_shared[3] = m_linkCount;
}

// A machine that was started again wants to be linked. It waits for the end of a
// game that is played here, which does not go on with it: alone until then
bool CModel2Comm::MayRelink()
{
  if (m_playing)
    GoAlone();
  return !m_playing;
}

// The master: a board of the running ring is not linked, its game started it
// again (after the test menu, or a link given up). The link frames go round
// once more; the other games see no change
void CModel2Comm::AskRelink(int dataSize)
{
  if ((m_relinking && m_relinkTicks < RELINK_TICKS) || !MayRelink())
    return;
  InfoLog("Model 2 communication board: a machine was started again, linking it.");
  m_relinking = true;
  m_relinkTicks = 0;
  m_buffer0[0] = 0xff;
  m_buffer0[1] = 0x01;
  m_buffer0[2] = 0x00;
  m_buffer0[3] = 0x01;
  SendFrame(dataSize);
}

// FF and FE on a ring that runs (see Tick() for a ring that does not)
void CModel2Comm::Relink(bool isMaster, bool isSlave, int dataSize)
{
  uint8_t idx = m_buffer0[0];
  if (idx == 0xff && !isMaster)
  {
    // The master is back. Some games cannot be started without it, and wait for
    // ever: again from the start
    if (m_alone && m_gameState.waitsAlone && m_stillTicks > STILL_TICKS)
    {
      InfoLog("Model 2 communication board: this machine's game waited for the master, it is started again.");
      m_stillTicks = 0;
      m_restart = true;
    }
    if (m_restart || !MayRelink())
      return;
  }
  m_buffer0[3] = 0x01;    // for a board that is linked now: the ring was running
  if (idx == 0xff)
  {
    if (isMaster)
    {
      if (!m_relinking)
        return;   // one more of the first link's
      m_linkCount = m_buffer0[1];
      m_buffer0[0] = 0xfe;
      m_buffer0[2] = m_linkCount;
    }
    else if (isSlave)
      m_buffer0[1]++;
    SendFrame(dataSize);
  }
  else if (idx == 0xfe)
  {
    if (isMaster)
      m_relinking = false;
    else
    {
      m_linkID = isSlave ? m_buffer0[1] : 0;
      m_linkCount = m_buffer0[2];
      if (isSlave)
        m_buffer0[1]--;
      SendFrame(dataSize);
    }
    m_shared[2] = m_linkID;
    m_shared[3] = m_linkCount;
    Rejoin();
  }
}

// The whole rounds that have arrived and are not read
unsigned CModel2Comm::RoundsWaiting()
{
  while (m_link && m_connected && m_link->CheckDataAvailable())
  {
    // (an empty one: a machine alone, trying its connection)
    std::vector<uint8_t> &frame = m_link->Receive();
    if (!frame.empty())
      m_arrived.push_back(std::move(frame));
  }
  return (unsigned) std::count_if(m_arrived.begin(), m_arrived.end(), [](const std::vector<uint8_t> &frame) { return frame[0] == 0xfc; });
}

// One frame into m_buffer0: its size, or 0 if there is none (wait: until one
// arrives or the ring is cut)
int CModel2Comm::ReadFrame(int dataSize, bool wait)
{
  if (!m_link)
  {
    if (m_loopback.empty())
      return 0;
    std::vector<uint8_t> frame = std::move(m_loopback.front());
    m_loopback.pop_front();
    memcpy(m_buffer0, frame.data(), std::min<size_t>(frame.size(), sizeof(m_buffer0)));
    return (int) frame.size();
  }
  if (!m_connected)
    m_arrived.clear();
  RoundsWaiting();
  if (m_arrived.empty() && wait)
  {
    if (!m_connected || !m_link->WaitForData(SILENCE_TICKS * 1000 / 58))
      GoAlone();    // nothing to wait for
    RoundsWaiting();
  }
  if (m_arrived.empty())
    return 0;
  std::vector<uint8_t> frame = std::move(m_arrived.front());
  m_arrived.pop_front();
  memcpy(m_buffer0, frame.data(), std::min<size_t>(frame.size(), sizeof(m_buffer0)));
  (void) dataSize;
  return (int) frame.size();
}

void CModel2Comm::SendData(uint8_t frameType, int frameStart, int frameSize, int dataSize)
{
  m_buffer0[0] = frameType;
  for (int i = 0; i < frameSize; i++)
    m_buffer0[1 + i] = m_shared[(frameStart + i) & 0x3fff];
  SendFrame(dataSize);
}

void CModel2Comm::SendFrame(int dataSize)
{
  if (!m_link)
  {
    m_loopback.emplace_back(m_buffer0, m_buffer0 + dataSize);
    return;
  }
  if (m_connected)
    m_link->Send(m_buffer0, dataSize);
}

void CModel2Comm::SaveState(CBlockFile *file)
{
  file->NewBlock("Model 2 comm", __FILE__);
  file->Write(m_shared, sizeof(m_shared));
  file->Write(m_zfg);
  file->Write(m_cn);
  file->Write(m_fg);
  file->Write(m_linkEnable);
  file->Write(m_linkTimer);
  file->Write(m_linkAlive);
  file->Write(m_linkID);
  file->Write(m_linkCount);
  file->Write(m_zfgDelay);
  // the loopback frames (not the network's)
  uint32_t n = (uint32_t) m_loopback.size();
  file->Write(n);
  for (const auto &frame : m_loopback)
  {
    uint32_t size = (uint32_t) frame.size();
    file->Write(size);
    file->Write(frame.data(), size);
  }
}

void CModel2Comm::LoadState(CBlockFile *file)
{
  if (Result::OKAY != file->FindBlock("Model 2 comm"))
  {
    ErrorLog("Unable to load Model 2 communication board state. Save state file is corrupt.");
    return;
  }
  file->Read(m_shared, sizeof(m_shared));
  file->Read(m_zfg);
  file->Read(m_cn);
  file->Read(m_fg);
  file->Read(m_linkEnable);
  file->Read(m_linkTimer);
  file->Read(m_linkAlive);
  file->Read(m_linkID);
  file->Read(m_linkCount);
  file->Read(m_zfgDelay);
  uint32_t n = 0;
  file->Read(n);
  m_loopback.clear();
  for (uint32_t i = 0; i < n && i < 64; i++)
  {
    uint32_t size = 0;
    file->Read(size);
    std::vector<uint8_t> frame(std::min<uint32_t>(size, 0x4000));
    file->Read(frame.data(), (uint32_t) frame.size());
    m_loopback.push_back(std::move(frame));
  }
}
