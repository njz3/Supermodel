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
 * Model1Comm.cpp
 *
 * The Model 1 communication board: MAME's m1comm (M1COMM_SIMULATION), its
 * sockets replaced by CNetBoardLink, or by a loopback when not networked.
 *
 * Based on original work by Ariane Fugmann in MAME. Portions Copyright (c)
 * Ariane Fugmann, used under the BSD 3-Clause License: see Docs/README.txt.
 */

#include "Model1/Model1Comm.h"
#include "Model3/NetBoardLink.h"
#include "BlockFile.h"
#include "OSD/Logger.h"
#include "OSD/Thread.h"
#include <algorithm>
#include <chrono>
#include <cstring>

// The master's link timer, 58 fps * 4 s. A slave asks to be linked to a ring that runs after some frames
static constexpr unsigned LINK_TIMER = 0xe8;
static constexpr unsigned ASK_TIMER = LINK_TIMER - 16;
// As CModel2Comm: the ring is cut if nothing comes for this long (vblanks, 10 s), the frames that a machine sends
// meanwhile, and the link frames sent again if they have not come round
static constexpr unsigned SILENCE_TICKS = 10 * 58;
static constexpr unsigned ALONE_SEND_TICKS = 29;
static constexpr unsigned RELINK_TICKS = 2 * 58;
// As CModel2Comm's GAME_STATES: the start of Wing War waits for the others to
// have 1 in this byte of their data, which is 0 once the game has started. A
// machine started again alone sees its own for a time after its link (22 s)
static constexpr int WINGWAR_STATE = 0x01;
static constexpr unsigned LATE_TICKS = 22 * 58;
// As CModel2Comm: the game waits for a machine that has left (vblanks, 30 s)
static constexpr unsigned STILL_TICKS = 30 * 58;
// These bits are set in a game of Virtua Racing or Wing War (see MayRelink())
static constexpr int VR_PLAY = 0x01, WINGWAR_PLAY = 0x02;
static constexpr uint8_t VR_PLAY_MASK = 0x04, WINGWAR_PLAY_MASK = 0x08;
// The end of a game on Wing War's slave: it has 4 in the first byte, until the
// master has 0 in the two others
static constexpr int WINGWAR_END = 0x27, WINGWAR_ENTRY1 = 0x25, WINGWAR_ENTRY2 = 0x29;

CModel1Comm::CModel1Comm() :
    m_shared{},
    m_buffer0{}
{
}

CModel1Comm::~CModel1Comm()
{
  m_quit = true;
  if (m_link)
    m_link->Cancel();
  if (m_connectThread.joinable())
    m_connectThread.join();
}

void CModel1Comm::Init(std::shared_ptr<CNetServer> server, const std::string &address, uint16_t port, bool frameSync, const std::string &game)
{
  m_frameSync = frameSync;
  m_wingWar = game == "wingwar";
  if (server)
  {
    m_link = std::make_unique<CNetBoardLink>(server, LinkTypes::Model1Comm, address, port);
    m_connectThread = std::thread(&CModel1Comm::ConnectProc, this);
  }
}

// As CModel2Comm: the output connection, then the previous machine's, for as
// long as the game runs
void CModel1Comm::ConnectProc()
{
  Thread::SetCurrentName("Model1CommConnect");
  while (!m_quit)
  {
    if (m_link->Connected())
    {
      if (!m_connected)
        InfoLog("Model 1 communication board: connected.");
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

// MAME: both sockets are open
bool CModel1Comm::LinesOpen() const
{
  return !m_link || m_connected;
}

void CModel1Comm::Reset()
{
  // MAME's device_reset (the board stays disabled until the game writes CN)
  m_zfg = 0;
  m_cn = 0;
  m_fg = 0;
  m_linkEnable = 0;
  m_linkAlive = 0;
  m_linkTimer = 0;
  m_relinking = false;
  m_alone = false;
  m_loopback.clear();
}

void CModel1Comm::WriteCN(uint8_t data)
{
  m_cn = data & 1;
  if (!m_cn)
  {
    // reset command
    m_linkEnable = 0;
    m_zfg = 0;
  }
  else
  {
    // init command
    m_linkEnable = 1;
    m_linkID = 0;
    m_linkAlive = 0;
    m_linkCount = 0;
    m_linkTimer = LINK_TIMER;
    m_relinking = false;
    m_relinkTicks = 0;
    m_lateTicks = 0;
    m_playing = false;
    m_stillTicks = 0;
    m_playingLinked = false;
    m_alone = false;
    m_silence = 0;
  }
}

void CModel1Comm::WriteFG(uint8_t data)
{
  if (!m_cn)
    return;
  m_fg = data & 1;
}

void CModel1Comm::Tick()
{
  if (m_linkEnable != 1)
    return;

  int recv = 0;
  int idx = 0;

  bool isMaster = m_shared[1] == 1;
  bool isSlave = m_shared[1] == 2;
  bool isRelay = m_shared[1] == 0;

  if (m_linkAlive == 2)
  {
    // link failed
    m_shared[0] = 0xff;
    return;
  }
  else if (m_linkAlive == 0)
  {
    // link not yet established
    m_shared[0] = 0x05;

    if (LinesOpen())
    {
      recv = ReadFrame();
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
            m_lateTicks = m_buffer0[2] ? LATE_TICKS : 0;
            m_linkTimer = 0;
          }
          else
          {
            // a slave takes its own id, a relay does nothing
            if (isSlave)
            {
              m_buffer0[1]++;
              m_linkID = m_buffer0[1];
            }
            SendFrame();
          }
        }
        else if (idx == 0xfe)
        {
          // FE: link size
          m_lateTicks = m_buffer0[2] ? LATE_TICKS : 0;
          if (isSlave || isRelay)
          {
            m_linkCount = m_buffer0[1];
            SendFrame();
          }
          InfoLog("Model 1 communication board: link established, id %d of %d.", m_linkID, m_linkCount);
          m_linkAlive = 1;
          m_zfg = 1;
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
          SendFrame();
        }

        recv = m_linkAlive == 0 ? ReadFrame() : 0;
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
          SendFrame();
        }
        else if (m_linkTimer == 0)
        {
          // second packet
          m_buffer0[0] = 0xfe;
          m_buffer0[1] = m_linkCount;
          m_buffer0[2] = m_lateTicks > 0;
          SendFrame();
          InfoLog("Model 1 communication board: link established, id %d of %d.", m_linkID, m_linkCount);
          m_linkAlive = 1;
          m_zfg = 1;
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

    // a game under way, and whether another machine is in it (or was, when the
    // ring was cut)
    m_playing = Playing(FRAME_START);
    if (!m_playing || !m_alone)
      m_playingLinked = false;
    for (int id = 1; id <= m_linkCount && m_playing && !m_alone; id++)
      m_playingLinked |= id != m_linkID && Playing(FRAME_START + id * FRAME_SIZE);
    m_stillTicks = !memcmp(m_lastData, m_shared + FRAME_START, FRAME_SIZE) ? m_stillTicks + 1 : 0;
    memcpy(m_lastData, m_shared + FRAME_START, FRAME_SIZE);
    ReadRing();

    // a machine has left: this one's game goes on without it
    if (m_link && !m_alone && (!m_connected || ++m_silence > SILENCE_TICKS))
      GoAlone();

    // the answer of a master that has left
    if (m_alone && m_wingWar && !isMaster && m_shared[FRAME_START + WINGWAR_END] == 0x04)
    {
      int frameOffset = FRAME_START + FRAME_SIZE;   // its id is 1
      m_shared[(frameOffset + WINGWAR_ENTRY1) & 0xfff] = 0x00;
      m_shared[(frameOffset + WINGWAR_ENTRY2) & 0xfff] = 0x00;
    }

    // wait for the vsync (MAME's -comm_framesync)
    m_linkTimer = m_frameSync && !m_alone ? 1 : 0;

    // a relay sends no data of its own
    if (m_linkID != 0)
    {
      // the game's ready-to-send flag
      if (m_shared[4] != 0)
      {
        if (!m_alone)
          SendData(m_linkID, FRAME_START, FRAME_SIZE);
        // and its own slot of the ring buffer
        int frameOffset = FRAME_START + m_linkID * FRAME_SIZE;
        for (int j = 0; j < FRAME_SIZE; j++)
          m_shared[(frameOffset + j) & 0xfff] = m_shared[(FRAME_START + j) & 0xfff];
      }

      // the status bytes, then vsync. Alone, the vsync now and then: it comes
      // back if the ring is whole again
      if (isMaster && (!m_alone || ++m_aloneTicks % ALONE_SEND_TICKS == 0))
      {
        if (!m_alone)
          SendData(0xfd, 0x06, 0x0a);
        m_buffer0[0] = 0xfc;
        m_buffer0[1] = 0x01;
        SendFrame();
      }
    }
    // the others send an empty frame (the connection breaks if nobody is there)
    if (m_alone && !isMaster && m_connected && ++m_aloneTicks % ALONE_SEND_TICKS == 0)
      m_link->Send(nullptr, 0);

    m_shared[5] = 0x00;
  }
}

// The linked ring's frames that have arrived, one round (up to the vsync) for a
// vblank, as CModel2Comm. One more round may wait for the next vblank
void CModel1Comm::ReadRing()
{
  bool isMaster = m_shared[1] == 1;
  bool isSlave = m_shared[1] == 2;

  do
  {
    // waiting for the vsync (frame sync): the read waits
    int recv = ReadFrame(m_linkTimer == 1);
    while (recv > 0)
    {
      int idx = m_buffer0[0];
      if (idx > 0 && idx <= m_linkCount)
      {
        // another cabinet's data: into its slot of the ring buffer, and on
        if (idx != m_linkID)
        {
          int frameOffset = FRAME_START + idx * FRAME_SIZE;
          for (int j = 0; j < FRAME_SIZE; j++)
            m_shared[(frameOffset + j) & 0xfff] = m_buffer0[1 + j];
          if (m_lateTicks > 0 && m_wingWar)
            m_shared[(frameOffset + WINGWAR_STATE) & 0xfff] = m_shared[FRAME_START + WINGWAR_STATE];
          m_silence = 0;
          Rejoin();
          SendFrame();
        }
      }
      else if (idx == 0xfc)
      {
        // FC: vsync
        m_linkTimer = 0;
        if (m_buffer0[1] == 0x01)
        {
          // it went round linked boards only
          m_silence = 0;
          Rejoin();
        }
        if (!isMaster)
          SendFrame();
        else if (m_buffer0[1] == 0x00)
          AskRelink();
        if (RoundsWaiting() <= 1)
          break;
      }
      else if (idx == 0xfd)
      {
        // FD: the master's status bytes
        if (!isMaster)
        {
          for (int j = 0; j < 0x0a; j++)
            m_shared[0x06 + j] = m_buffer0[1 + j];
          SendFrame();
        }
      }
      else if (idx == 0xff || idx == 0xfe)
        Relink(isMaster, isSlave);
      recv = ReadFrame();
    }
  } while (m_linkTimer == 1 && m_linkAlive == 1);
}

// The ring is cut: the game runs on alone, until the ring is whole again
void CModel1Comm::GoAlone()
{
  if (m_alone)
    return;
  InfoLog("Model 1 communication board: a machine has left the link, this one goes on alone until it is back.");
  m_alone = true;
  m_aloneTicks = 0;
  m_relinking = false;
  m_linkTimer = 0;
}

void CModel1Comm::Rejoin()
{
  if (!m_alone)
    return;
  InfoLog("Model 1 communication board: the link is back, id %d of %d.", m_linkID, m_linkCount);
  m_alone = false;
  m_silence = 0;
}

// A machine that was started again wants to be linked. It waits for the end of a
// game that is played here alone. A game played with another machine may never
// end without it: this machine has to start again too (see TakeRestart())
bool CModel1Comm::MayRelink()
{
  if (!m_playing)
    return true;
  GoAlone();
  if (m_playingLinked && !m_restart)
  {
    InfoLog("Model 1 communication board: the other machine of this game was started again, so is this one.");
    m_restart = true;
  }
  return false;
}

// A game under way in a machine's data
bool CModel1Comm::Playing(int frameOffset) const
{
  return (m_shared[(frameOffset + (m_wingWar ? WINGWAR_PLAY : VR_PLAY)) & 0xfff] &
          (m_wingWar ? WINGWAR_PLAY_MASK : VR_PLAY_MASK)) != 0;
}

// The master: a board of the running ring is not linked, its game started it
// again. The link frames go round once more; the other games see no change
void CModel1Comm::AskRelink()
{
  if ((m_relinking && m_relinkTicks < RELINK_TICKS) || !MayRelink())
    return;
  InfoLog("Model 1 communication board: a machine was started again, linking it.");
  m_relinking = true;
  m_relinkTicks = 0;
  m_buffer0[0] = 0xff;
  m_buffer0[1] = 0x01;
  m_buffer0[2] = 0x01;
  SendFrame();
}

// FF and FE on a ring that runs (see Tick() for a ring that does not)
void CModel1Comm::Relink(bool isMaster, bool isSlave)
{
  uint8_t idx = m_buffer0[0];
  if (idx == 0xff && !isMaster)
  {
    // The master is back (as CModel2Comm)
    if (m_alone && m_stillTicks > STILL_TICKS)
    {
      InfoLog("Model 1 communication board: this machine's game waited for the master, it is started again.");
      m_stillTicks = 0;
      m_restart = true;
    }
    if (m_restart || !MayRelink())
      return;
  }
  m_buffer0[2] = 0x01;    // for a board that is linked now: the ring was running
  if (idx == 0xff)
  {
    if (isMaster)
    {
      if (!m_relinking)
        return;   // one more of the first link's
      m_linkCount = m_buffer0[1];
      m_buffer0[0] = 0xfe;
    }
    else if (isSlave)
    {
      m_buffer0[1]++;
      m_linkID = m_buffer0[1];
    }
    SendFrame();
  }
  else
  {
    if (isMaster)
      m_relinking = false;
    else
    {
      m_linkCount = m_buffer0[1];
      SendFrame();
    }
    m_shared[2] = m_linkID;
    m_shared[3] = m_linkCount;
    Rejoin();
  }
}

// The whole rounds that have arrived and are not read
unsigned CModel1Comm::RoundsWaiting()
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
int CModel1Comm::ReadFrame(bool wait)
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
  return (int) frame.size();
}

void CModel1Comm::SendData(uint8_t frameType, int frameStart, int frameSize)
{
  m_buffer0[0] = frameType;
  for (int i = 0; i < frameSize; i++)
    m_buffer0[1 + i] = m_shared[(frameStart + i) & 0xfff];
  SendFrame();
}

void CModel1Comm::SendFrame()
{
  if (!m_link)
  {
    m_loopback.emplace_back(m_buffer0, m_buffer0 + DATA_SIZE);
    return;
  }
  if (m_connected)
    m_link->Send(m_buffer0, DATA_SIZE);
}

void CModel1Comm::SaveState(CBlockFile *file)
{
  file->NewBlock("Model 1 comm", __FILE__);
  file->Write(m_shared, sizeof(m_shared));
  file->Write(m_zfg);
  file->Write(m_cn);
  file->Write(m_fg);
  file->Write(m_linkEnable);
  file->Write(m_linkTimer);
  file->Write(m_linkAlive);
  file->Write(m_linkID);
  file->Write(m_linkCount);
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

void CModel1Comm::LoadState(CBlockFile *file)
{
  if (Result::OKAY != file->FindBlock("Model 1 comm"))
  {
    ErrorLog("Unable to load Model 1 communication board state. Save state file is corrupt.");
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
  uint32_t n = 0;
  file->Read(n);
  m_loopback.clear();
  for (uint32_t i = 0; i < n && i < 64; i++)
  {
    uint32_t size = 0;
    file->Read(size);
    std::vector<uint8_t> frame(std::min<uint32_t>(size, sizeof(m_buffer0)));
    file->Read(frame.data(), (uint32_t) frame.size());
    m_loopback.push_back(std::move(frame));
  }
}
