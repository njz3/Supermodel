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
 * NetAuto.cpp
 *
 * See NetAuto.h. The message, a UDP broadcast on NetAutoPort:
 *
 *    SMLINK1 <game> <tag> <number> <state> <value> <port> [<address>:<port> ...]
 *
 *    tag      random, one per machine
 *    number   1.., 0 while the machine chooses
 *    state    0 choosing, 1 in the session (value: milliseconds left before
 *             it ends), 2 running (value: bit k-1 set for each machine k of
 *             its ring), 3 leaving
 *    port     the machine's net board port
 *    then, when it runs, each machine of its ring in the order of the numbers:
 *             address (8 hexadecimal digits, 192.168.1.2 is c0a80102) and port
 *
 * Numbers: the smallest that no machine of the session has, the machines
 * choosing at the same time taking the free numbers in the order of their
 * addresses (then tags). The session ends at the earliest end any machine
 * says, so all of them end it at the same time.
 *
 * A machine that starts hears the rings that run. A place of a ring that has its
 * own address, and that no machine says it has any more, is the one it left: it
 * takes it again. A machine that runs answers at once to one that is choosing,
 * so that a lost message does not hide its ring.
 */

#ifdef SUPERMODEL_WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#endif

#include "NetAuto.h"
#include "OSD/Logger.h"
#include "Util/Format.h"

#ifdef SUPERMODEL_WIN32

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <thread>
#include <vector>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")

namespace
{
  constexpr int MAX_MACHINES = 8;
  constexpr DWORD LISTEN_MS = 1500;     // heard before choosing
  constexpr DWORD ALIVE_MS = 3500;      // a machine not heard for longer is gone
  constexpr size_t MESSAGE_SIZE = 320;  // the longest, with a ring of 8
  constexpr int   JOIN_MS = 1500;       // a session that ends sooner is not joined: the others would not all hear it

  struct Place
  {
    ULONG    ip = 0;      // 0: no machine
    unsigned port = 0;
  };

  using Ring = std::array<Place, MAX_MACHINES + 1>;   // by number, 1..

  struct Peer
  {
    ULONG    ip;
    unsigned tag;
    int      number;
    int      state;
    unsigned value;
    unsigned port;
    DWORD    seen;
    bool     session;     // heard during a session that this machine can be in (else: it runs, in another ring)
    Ring     ring;        // state 2
  };

  std::vector<Peer> s_peers;
  SOCKET            s_socket = INVALID_SOCKET;
  unsigned          s_tag;
  ULONG             s_mine, s_mask;
  unsigned          s_udpPort;
  std::string       s_game;
  std::thread       s_beacon;
  std::atomic_bool  s_quit = false;

  std::string IPText(ULONG ip)
  {
    char t[20];
    snprintf(t, sizeof t, "%u.%u.%u.%u", unsigned(ip & 0xff), unsigned(ip >> 8 & 0xff), unsigned(ip >> 16 & 0xff), unsigned(ip >> 24));
    return t;
  }

  ULONG IPValue(const char *text)
  {
    unsigned b[4];
    char end;
    if (sscanf_s(text, "%u.%u.%u.%u%c", &b[0], &b[1], &b[2], &b[3], &end, 1) != 4 || b[0] > 255 || b[1] > 255 || b[2] > 255 || b[3] > 255)
      return 0;
    return b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24;
  }

  // The card the machines share: an Ethernet or Wi-Fi card with an IPv4
  // address, one with a gateway first, a private address next; VPNs and
  // virtual cards left out. card (192.168.1) picks the one whose address
  // starts so.
  bool FindCard(const std::string &card)
  {
    ULONG size = 0;
    if (GetAdaptersInfo(nullptr, &size) != ERROR_BUFFER_OVERFLOW)
      return false;
    std::vector<unsigned char> buffer(size);
    IP_ADAPTER_INFO *list = reinterpret_cast<IP_ADAPTER_INFO *>(buffer.data());
    if (GetAdaptersInfo(list, &size) != NO_ERROR)
      return false;
    int best = 0;
    for (IP_ADAPTER_INFO *a = list; a; a = a->Next)
    {
      static const char *virt[] = { "vpn", "teamviewer", "virtual", "hyper-v", "vmware", "virtualbox", "tap-", "tap ", "tailscale",
                                    "zerotier", "radmin", "hamachi", "wireguard", "loopback", "bluetooth", "wintun", "npcap" };
      std::string desc = a->Description;
      std::transform(desc.begin(), desc.end(), desc.begin(), [](unsigned char c) { return char(tolower(c)); });
      bool skip = a->Type != MIB_IF_TYPE_ETHERNET && a->Type != IF_TYPE_IEEE80211;
      for (const char *v : virt)
        skip = skip || desc.find(v) != std::string::npos;
      for (IP_ADDR_STRING *ip = &a->IpAddressList; ip && !skip; ip = ip->Next)
      {
        ULONG addr = IPValue(ip->IpAddress.String), mask = IPValue(ip->IpMask.String);
        if (!addr || (addr & 0xff) == 127 || (addr & 0xffff) == 0xfea9 || !mask)
          continue;
        int score = 1;
        if (a->GatewayList.IpAddress.String[0] && strcmp(a->GatewayList.IpAddress.String, "0.0.0.0"))
          score += 4;
        if ((addr & 0xff) == 10 || (addr & 0xffff) == 0xa8c0 || ((addr & 0xff) == 172 && (addr >> 8 & 0xf0) == 16))
          score += 2;
        if (!card.empty())
          score = !strncmp(ip->IpAddress.String, card.c_str(), card.size()) ? score + 100 : 0;
        if (score > best)
        {
          best = score;
          s_mine = addr;
          s_mask = mask;
        }
      }
    }
    return best > 0;
  }

  unsigned Mask(const Ring &ring)
  {
    unsigned mask = 0;
    for (int k = 1; k <= MAX_MACHINES; k++)
      mask |= ring[k].ip ? 1u << (k - 1) : 0;
    return mask;
  }

  void Say(int number, int state, unsigned value, unsigned port, const Ring *ring = nullptr)
  {
    char msg[MESSAGE_SIZE];
    int n = snprintf(msg, sizeof msg, "SMLINK1 %.63s %u %d %d %u %u", s_game.c_str(), s_tag, number, state, value, port);
    for (int k = 1; ring && k <= MAX_MACHINES; k++)
      if ((*ring)[k].ip)
        n += snprintf(msg + n, sizeof msg - n, " %08lx:%u", ntohl((*ring)[k].ip), (*ring)[k].port);
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons(u_short(s_udpPort));
    to.sin_addr.s_addr = s_mine | ~s_mask;
    sendto(s_socket, msg, n, 0, reinterpret_cast<const sockaddr *>(&to), sizeof to);
  }

  bool Alive(const Peer &p)
  {
    return GetTickCount() - p.seen < ALIVE_MS;
  }

  // What another machine said within ms: its index, -1 nothing
  int Hear(int ms)
  {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(s_socket, &set);
    timeval tv = { ms / 1000, ms % 1000 * 1000 };
    const int ready = select(0, &set, nullptr, nullptr, &tv);
    if (ready < 0)
      Sleep(ms);
    if (ready <= 0)
      return -1;
    char msg[MESSAGE_SIZE], game[64];
    sockaddr_in from = {};
    int len = sizeof from;
    int n = recvfrom(s_socket, msg, sizeof msg - 1, 0, reinterpret_cast<sockaddr *>(&from), &len);
    if (n <= 0)
      return -1;
    msg[n] = 0;
    Peer p = {};
    int read = 0;
    if (sscanf_s(msg, "SMLINK1 %63s %u %d %d %u %u%n", game, unsigned(sizeof game), &p.tag, &p.number, &p.state, &p.value, &p.port, &read) != 6 ||
        _stricmp(game, s_game.c_str()) || p.tag == s_tag || (from.sin_addr.s_addr & s_mask) != (s_mine & s_mask))
      return -1;
    p.ip = from.sin_addr.s_addr;
    p.seen = GetTickCount();
    p.session = p.state == 1;
    if (p.state == 3)
    {
      s_peers.erase(std::remove_if(s_peers.begin(), s_peers.end(), [&p](const Peer &q) { return q.tag == p.tag; }), s_peers.end());
      return -1;
    }
    if (p.state == 2)
    {
      std::istringstream places(msg + read);
      for (int k = 1; k <= MAX_MACHINES; k++)
      {
        unsigned long ip = 0;
        unsigned port = 0;
        char colon = 0;
        if (!(p.value >> (k - 1) & 1))
          continue;
        if (!(places >> std::hex >> ip >> colon >> std::dec >> port) || colon != ':' || !ip || !port || port > 65535)
        {
          p.ring = {};
          break;
        }
        p.ring[k] = { htonl(ip), port };
      }
    }
    for (size_t i = 0; i < s_peers.size(); i++)
      if (s_peers[i].tag == p.tag)
      {
        p.session = p.session || s_peers[i].session;
        s_peers[i] = p;
        return int(i);
      }
    if (s_peers.size() >= 32)   // (those gone for long make room)
      s_peers.erase(std::remove_if(s_peers.begin(), s_peers.end(), [](const Peer &q) { return !Alive(q); }), s_peers.end());
    if (s_peers.size() >= 32)
      return -1;
    s_peers.push_back(p);
    return int(s_peers.size() - 1);
  }

  // In this machine's session, or in the ring made at its end
  bool InSession(const Peer &p)
  {
    return Alive(p) && p.session && p.state >= 1 && p.number >= 1 && p.number <= MAX_MACHINES;
  }

  // The number's port is taken by another ring's machine on this computer
  bool PortTaken(int number, unsigned basePort)
  {
    for (const Peer &p : s_peers)
      if (Alive(p) && !p.session && p.state == 2 && p.ip == s_mine && p.port == basePort + number - 1)
        return true;
    return false;
  }

  bool Before(ULONG ipA, unsigned tagA, ULONG ipB, unsigned tagB)
  {
    return ntohl(ipA) != ntohl(ipB) ? ntohl(ipA) < ntohl(ipB) : tagA < tagB;
  }

  int Choose(unsigned basePort)
  {
    bool taken[MAX_MACHINES + 1] = {};
    int rank = 0;
    for (int k = 1; k <= MAX_MACHINES; k++)
      taken[k] = PortTaken(k, basePort);
    for (const Peer &p : s_peers)
      if (InSession(p))
        taken[p.number] = true;
      else if (Alive(p) && p.state == 0 && Before(p.ip, p.tag, s_mine, s_tag))
        rank++;
    for (int k = 1; k <= MAX_MACHINES; k++)
      if (!taken[k] && rank-- == 0)
        return k;
    return 0;
  }

  // This machine's place in a ring that runs without it: its number, and the
  // ring. 0: none. Several machines of one computer that choose at the same
  // time take the free places in the order of their tags
  int FormerPlace(Ring &ring)
  {
    int rank = 0;
    for (const Peer &p : s_peers)
      if (Alive(p) && p.state == 0 && p.ip == s_mine && p.tag < s_tag)
        rank++;
    std::vector<unsigned> seen;   // ports (several machines say the same ring)
    for (const Peer &p : s_peers)
      for (int k = 1; Alive(p) && p.state == 2 && k <= MAX_MACHINES; k++)
      {
        const Place &place = p.ring[k];
        if (place.ip != s_mine || std::find(seen.begin(), seen.end(), place.port) != seen.end())
          continue;
        if (std::any_of(s_peers.begin(), s_peers.end(), [&place](const Peer &q) { return Alive(q) && q.state >= 1 && q.ip == s_mine && q.port == place.port; }))
          continue;
        seen.push_back(place.port);
        if (rank-- == 0)
        {
          ring = p.ring;
          return k;
        }
      }
    return 0;
  }

  void Close()
  {
    if (s_socket != INVALID_SOCKET)
      closesocket(s_socket);
    s_socket = INVALID_SOCKET;
  }

  // The ring is made: this machine's place and the next one, and the thread that says it runs
  NetAutoResult Run(int number, const Ring &ring, bool lastFirst)
  {
    std::vector<int> numbers;
    for (int k = 1; k <= MAX_MACHINES; k++)
      if (ring[k].ip)
        numbers.push_back(k);
    size_t at = std::find(numbers.begin(), numbers.end(), number) - numbers.begin();
    const Place &next = ring[numbers[(at + (lastFirst ? numbers.size() - 1 : 1)) % numbers.size()]];

    NetAutoResult r;
    r.linked = true;
    r.number = int(at) + 1;     // no gap: a number can be missing (a machine gone, a port taken), and the games need a 1
    r.count = int(numbers.size());
    r.portIn = ring[number].port;
    r.nextAddress = next.ip == s_mine ? "127.0.0.1" : IPText(next.ip);
    r.nextPort = next.port;
    std::string list;
    for (int k : numbers)
      list += Util::Format() << (list.empty() ? "" : ", ") << k << " " << IPText(ring[k].ip) << ":" << ring[k].port;
    InfoLog("Automatic link: this machine is %d of %d (%s), the ring: %s; next %s:%u.", r.number, r.count, IPText(s_mine).c_str(), list.c_str(),
            r.nextAddress.c_str(), r.nextPort);

    // Running: said every second, and at once to a machine that is choosing
    s_quit = false;
    s_beacon = std::thread([number, ring]() {
      DWORD said = GetTickCount() - 1000;
      while (!s_quit)
      {
        const DWORD since = GetTickCount() - said;
        int i = -1;
        if (since < 1000)
          i = Hear(50);
        if (since >= 1000 || (since >= 200 && i >= 0 && s_peers[i].state == 0))
        {
          Say(number, 2, Mask(ring), ring[number].port, &ring);
          said = GetTickCount();
        }
      }
      Say(number, 3, 0, ring[number].port);
    });
    return r;
  }
}

NetAutoResult NetAutoFind(const std::string &game, unsigned basePort, unsigned udpPort, unsigned waitMs,
                          const std::string &card, bool lastFirst, const std::function<bool(const std::string &)> &status)
{
  NetAutoResult alone;
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa))
    return alone;
  s_game = game;
  s_udpPort = udpPort;
  s_peers.clear();
  if (!FindCard(card))
  {
    ErrorLog("Automatic link: no network card%s%s, the machine runs alone.", card.empty() ? "" : " starting with ", card.c_str());
    return alone;
  }
  s_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  BOOL on = TRUE;
  setsockopt(s_socket, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char *>(&on), sizeof on);
  setsockopt(s_socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char *>(&on), sizeof on);  // several machines on one computer
  sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = htons(u_short(udpPort));
  if (s_socket == INVALID_SOCKET || bind(s_socket, reinterpret_cast<const sockaddr *>(&a), sizeof a))
  {
    ErrorLog("Automatic link: UDP port %u not opened (%d), the machine runs alone.", udpPort, WSAGetLastError());
    Close();
    return alone;
  }
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  s_tag = unsigned(c.LowPart ^ GetCurrentProcessId() << 16 ^ GetTickCount() * 2654435761u);
  InfoLog("Automatic link on %s, UDP %u: the machines running %s, a session of %u ms.", IPText(s_mine).c_str(), udpPort, game.c_str(), waitMs);

  auto stopped = [&](const std::string &text) { return status && !status(text); };

  // Heard before choosing. A session about to end is left to end first: the
  // machines in it make their ring without this one.
  auto ending = [&]() {
    for (const Peer &p : s_peers)
      if (Alive(p) && p.state == 1 && int(p.seen + p.value - GetTickCount()) < JOIN_MS)
        return true;
    return false;
  };
  DWORD start = GetTickCount(), said = 0, shown = 0;
  while (GetTickCount() - start < LISTEN_MS || ending())
  {
    if (GetTickCount() - said >= 250)
    {
      Say(0, 0, 0, 0);
      said = GetTickCount();
    }
    Hear(50);
    if (GetTickCount() - shown >= 200)
    {
      shown = GetTickCount();
      if (stopped("Looking for the other machines..."))
      {
        Close();
        return alone;
      }
    }
  }
  // One of them runs without this machine, which left it: its place again
  Ring ring;
  if (int former = FormerPlace(ring))
  {
    InfoLog("Automatic link: this machine takes its place again in the ring that runs %s.", game.c_str());
    return Run(former, ring, lastFirst);
  }

  // The machines that run already have their ring. This one opens a session of
  // its own, or joins the one that is open: those started later make another ring
  int running = 0;
  for (Peer &p : s_peers)
    if (p.state != 1)
    {
      p.session = false;
      running += Alive(p) && p.state == 2;
    }
  if (running)
    InfoLog("Automatic link: %d machine%s already run%s %s, another ring is made with those started now.", running, running > 1 ? "s" : "", running > 1 ? "" : "s", game.c_str());

  // The session's end: the earliest one said, else this machine's
  DWORD end = GetTickCount() + waitMs;
  for (const Peer &p : s_peers)
    if (Alive(p) && p.state == 1 && int(p.seen + p.value - end) < 0)
      end = p.seen + p.value;

  // A number, kept when no machine before this one in the order says the same
  int number = 0;
  for (int round = 0; round < 4 && !number; round++)
  {
    number = Choose(basePort);
    if (!number)
      break;
    bool clash = false;
    for (DWORD t0 = GetTickCount(); GetTickCount() - t0 < 600 && !clash;)
    {
      if (GetTickCount() - said >= 150)
      {
        Say(number, 1, unsigned(std::max<int>(0, int(end - GetTickCount()))), basePort + number - 1);
        said = GetTickCount();
      }
      int i = Hear(50);
      clash = i >= 0 && InSession(s_peers[i]) && s_peers[i].number == number && Before(s_peers[i].ip, s_peers[i].tag, s_mine, s_tag);
    }
    if (clash)
    {
      InfoLog("Automatic link: number %d taken at the same time by another machine, chosen again.", number);
      number = 0;
    }
  }
  if (!number)
  {
    ErrorLog("Automatic link: no free number among 1..%d, the machine runs alone.", MAX_MACHINES);
    Close();
    return alone;
  }

  // The session: the others join it until its end
  while (int(end - GetTickCount()) > 0)
  {
    if (GetTickCount() - said >= 250)
    {
      Say(number, 1, unsigned(end - GetTickCount()), basePort + number - 1);
      said = GetTickCount();
    }
    int i = Hear(50);
    if (i >= 0)
    {
      const Peer &p = s_peers[i];
      if (p.state == 1 && int(p.seen + p.value - end) < 0)
        end = p.seen + p.value;
      if (InSession(p) && p.number == number && Before(p.ip, p.tag, s_mine, s_tag))
      {
        int again = Choose(basePort);
        InfoLog("Automatic link: %s is number %d too, this machine takes %d.", IPText(p.ip).c_str(), number, again);
        if (!again)
        {
          Close();
          return alone;
        }
        number = again;
      }
    }
    if (GetTickCount() - shown >= 200)
    {
      shown = GetTickCount();
      int others = 0;
      for (const Peer &p : s_peers)
        others += InSession(p);
      char text[160];
      snprintf(text, sizeof text, "Machine %d - %d other%s found - start in %d s", number, others, others == 1 ? "" : "s",
               std::max(0, int(end - GetTickCount()) + 999) / 1000);
      if (stopped(text))
      {
        Close();
        return alone;
      }
    }
  }

  // The ring: this machine and the session's others, in the order of their numbers
  ring = {};
  ring[number] = { s_mine, basePort + number - 1 };
  auto add = [&](const Peer &p) {
    if (InSession(p) && p.number != number)
      ring[p.number] = { p.ip, p.port ? p.port : basePort + p.number - 1 };
  };
  for (const Peer &p : s_peers)
    add(p);
  // The machines that ended the session at the same time say who they found:
  // one this machine missed is added
  for (DWORD t0 = GetTickCount(); GetTickCount() - t0 < 700;)
  {
    if (GetTickCount() - said >= 150)
    {
      Say(number, 2, Mask(ring), basePort + number - 1, &ring);
      said = GetTickCount();
    }
    int i = Hear(50);
    if (i >= 0 && s_peers[i].state == 2 && InSession(s_peers[i]))
    {
      add(s_peers[i]);
      for (int k = 1; k <= MAX_MACHINES; k++)
        if ((s_peers[i].value >> (k - 1) & 1) && !ring[k].ip)
          for (const Peer &p : s_peers)
            if (p.number == k)
              add(p);
    }
  }

  if (Mask(ring) == 1u << (number - 1))
  {
    InfoLog("Automatic link: no other machine found, this one runs alone.");
    Close();
    return alone;
  }
  return Run(number, ring, lastFirst);
}

void NetAutoStop()
{
  s_quit = true;
  if (s_beacon.joinable())
    s_beacon.join();
  Close();
}

#else

NetAutoResult NetAutoFind(const std::string &, unsigned, unsigned, unsigned, const std::string &, bool, const std::function<bool(const std::string &)> &)
{
  ErrorLog("Automatic link: not available on this system, the machine runs alone.");
  return NetAutoResult();
}

void NetAutoStop()
{
}

#endif  // SUPERMODEL_WIN32
